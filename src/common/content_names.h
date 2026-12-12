// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** Canonical lowercase identifier used by content catalogs and profiles. */
inline bool validContentId(std::string_view id) {
    return !id.empty() && id != "." && id != ".." &&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789._-") == std::string_view::npos;
}

/** Opaque identity for a local target, profile, installed copy or revision. */
inline bool validLocalContentId(std::string_view id) {
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

/** Relative resource name, with no empty, absolute or traversal components. */
inline bool validContentName(std::string_view name) {
    if (name.empty() || name.find(':') != std::string_view::npos || name.find('\0') != std::string_view::npos)
        return false;
    while (!name.empty()) {
        const auto end = name.find_first_of("/\\");
        const auto part = name.substr(0, end);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ' ||
            part.find_first_of("<>\"|?*") != std::string_view::npos)
            return false;
        for (unsigned char c : part)
            if (c < 32 || c == 127)
                return false;
        // DOS device names are reserved even with an extension.
        const auto stem = part.substr(0, part.find('.'));
        std::string device;
        for (char c : stem)
            device += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        while (!device.empty() && device.back() == ' ')
            device.pop_back();
        if (device == "CON" || device == "PRN" || device == "AUX" || device == "NUL" ||
            (device.size() == 4 && (device.starts_with("COM") || device.starts_with("LPT")) && device[3] >= '1' &&
             device[3] <= '9'))
            return false;
        if (end == std::string_view::npos)
            return true;
        name.remove_prefix(end + 1);
    }
    return false;
}

/** A whiteout ending in a separator hides descendants, not the exact file. */
inline bool validContentDeletion(std::string_view name) {
    if (!name.empty() && (name.back() == '/' || name.back() == '\\'))
        name.remove_suffix(1);
    return validContentName(name);
}

/**
 * Whether normalized deletions hide the normalized name `key`, by name or
 * by a folder above it.
 */
template<typename Set>
bool contentDeletionHides(const Set &deletions, std::string_view key) {
    if (deletions.empty())
        return false;
    if (deletions.count(std::string(key)))
        return true;
    for (auto slash = key.find('/'); slash != std::string_view::npos; slash = key.find('/', slash + 1))
        if (deletions.count(std::string(key.substr(0, slash + 1))))
            return true;
    return false;
}

/** Recognized RMS root manifest; nested files with this name are ordinary resources. */
inline bool isContentManifestName(std::string_view name) {
    constexpr std::string_view kManifest = "reluva.mod.ini";
    if (name.size() != kManifest.size())
        return false;
    for (size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != kManifest[i])
            return false;
    }
    return true;
}

/** Internal writable staging names, reserved at every path depth. */
inline bool isContentStageName(std::string_view name) {
    constexpr std::string_view kPrefix = ".rms-stage-";
    while (!name.empty()) {
        const auto end = name.find_first_of("/\\");
        const auto part = name.substr(0, end);
        if (part.size() >= kPrefix.size()) {
            bool matches = true;
            for (size_t i = 0; i < kPrefix.size(); ++i) {
                const char c = part[i];
                if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != kPrefix[i])
                    matches = false;
            }
            if (matches)
                return true;
        }
        if (end == std::string_view::npos)
            break;
        name.remove_prefix(end + 1);
    }
    return false;
}

/** RMS's own names: the root manifest and staging names at any depth.
 * They are never game resources, whichever layer or container lists them.
 */
inline bool isContentManagementName(std::string_view normalized) {
    return isContentManifestName(normalized) || isContentStageName(normalized);
}

/** Validates a list of canonical IDs, including duplicate detection. */
inline bool validContentIds(const std::vector<std::string> &ids) {
    std::set<std::string_view> seen;
    for (const auto &id : ids)
        if (!validContentId(id) || !seen.insert(id).second)
            return false;
    return true;
}

} // namespace reluva
