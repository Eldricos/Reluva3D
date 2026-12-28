// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_layout.h"

#include "common/text.h"

#include <algorithm>
#include <array>
#include <set>
#include <string_view>

namespace reluva {

namespace {

using text::equalsIgnoreCase;
using text::matchGlob;
using text::toLower;

std::string_view lastPart(std::string_view name) {
    const auto slash = name.rfind('/');
    return slash == std::string_view::npos ? name : name.substr(slash + 1);
}

std::string folderOf(std::string_view name) {
    const auto slash = name.rfind('/');
    return slash == std::string_view::npos ? std::string() : std::string(name.substr(0, slash));
}

std::string extension(std::string_view name) {
    const std::string_view part = lastPart(name);
    const auto dot = part.rfind('.');
    return dot == std::string_view::npos ? std::string() : toLower(part.substr(dot));
}

template<size_t N>
bool oneOf(const std::string &value, const std::array<std::string_view, N> &set) {
    return std::find(set.begin(), set.end(), value) != set.end();
}

// What Windows runs, or loads into what it runs.
constexpr std::array<std::string_view, 13> kPrograms = {".exe", ".dll", ".com", ".bat", ".cmd", ".scr", ".pif",
                                                        ".msi", ".vxd", ".drv", ".sys", ".ocx", ".cpl"};
constexpr std::array<std::string_view, 13> kPackages = {".zip", ".rar", ".7z",  ".cab", ".arj", ".lzh", ".lha",
                                                        ".ace", ".gz",  ".tgz", ".bz2", ".xz",  ".tar"};
// What mods' authors write about them, and pictures of them.
constexpr std::array<std::string_view, 15> kReadmes = {".txt", ".doc", ".rtf", ".htm",  ".html", ".pdf", ".nfo", ".diz",
                                                       ".url", ".wri", ".jpg", ".jpeg", ".png",  ".gif", ".bmp"};

bool isReadme(std::string_view name) {
    return oneOf(extension(name), kReadmes);
}

// Whether `name` is in the package folder `root` ("" being the top).
bool inFolder(std::string_view name, std::string_view root) {
    return root.empty() || equalsIgnoreCase(name.substr(0, root.size() + 1), std::string(root) + "/");
}

// The first few of `names`, for a message.
std::string listed(const std::vector<std::string> &names) {
    std::string out;
    const size_t shown = std::min<size_t>(names.size(), 3);
    for (size_t i = 0; i < shown; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > shown)
        out += " and " + std::to_string(names.size() - shown) + " more";
    return out;
}

bool plainSlotName(std::string_view name) {
    return name.size() <= 32 && std::all_of(name.begin(), name.end(), [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                      c == '_';
           });
}

// `name` as a slot of `slots`: the game's own spelling of one it has, the
// name as given for a new one, or empty if it can't be one.
std::string slotName(const ContentLayoutSlots &slots, std::string_view name) {
    for (const auto &existing : slots.existing)
        if (equalsIgnoreCase(existing, name))
            return existing;
    const bool reserved = std::any_of(slots.reserved.begin(), slots.reserved.end(),
                                      [&](const std::string &r) { return equalsIgnoreCase(r, name); });
    return slots.added && !reserved && plainSlotName(name) ? std::string(name) : std::string();
}

// Its game folders and top files, and anything not a readme beside them:
// one group for each folder of the package they're under.
void rootGroups(const ContentLayout &layout, const std::vector<std::string> &names, ContentLayoutCheck &out,
                std::vector<std::string> &strays) {
    std::vector<std::string> loose;
    const auto addTo = [&](const std::string &root, const std::string &name) {
        auto group = std::find_if(out.groups.begin(), out.groups.end(),
                                  [&](const ContentLayoutGroup &g) { return equalsIgnoreCase(g.root, root); });
        if (group == out.groups.end())
            group = out.groups.insert(out.groups.end(), {root, -1, "", {}});
        group->files.push_back(name);
    };
    for (const auto &name : names) {
        bool found = false;
        size_t start = 0;
        for (size_t slash = name.find('/'); slash != std::string::npos && !found; slash = name.find('/', start)) {
            const std::string_view part = std::string_view(name).substr(start, slash - start);
            found = std::any_of(layout.folders.begin(), layout.folders.end(),
                                [&](const std::string &f) { return equalsIgnoreCase(f, part); });
            if (found)
                addTo(start ? name.substr(0, start - 1) : std::string(), name);
            start = slash + 1;
        }
        // A game folder's file of that kind is the folder's, not the top's.
        if (!found && std::any_of(layout.files.begin(), layout.files.end(),
                                  [&](const std::string &pattern) { return matchGlob(lastPart(name), pattern); })) {
            addTo(folderOf(name), name);
            found = true;
        }
        if (!found)
            loose.push_back(name);
    }
    for (const auto &name : loose) {
        // The deepest way to lay it out that has it.
        ContentLayoutGroup *in = nullptr;
        for (auto &group : out.groups)
            if (inFolder(name, group.root) && (!in || group.root.size() > in->root.size()))
                in = &group;
        if (isReadme(name))
            out.readmes.push_back(name);
        else if (in)
            in->files.push_back(name);
        else
            strays.push_back(name);
    }
    std::stable_sort(
        out.groups.begin(), out.groups.end(),
        [](const ContentLayoutGroup &a, const ContentLayoutGroup &b) { return toLower(a.root) < toLower(b.root); });
}

// Each folder with a slot's marker, holding everything under it but a
// deeper one's; readmes and strays outside any.
void slotGroups(const ContentLayout &layout, const std::vector<std::string> &names, ContentLayoutCheck &out,
                std::vector<std::string> &strays, std::vector<std::string> &reasons) {
    for (const auto &name : names)
        for (size_t k = 0; k < layout.slots.size(); ++k) {
            if (!matchGlob(lastPart(name), layout.slots[k].marker))
                continue;
            const std::string root = folderOf(name);
            auto group = std::find_if(out.groups.begin(), out.groups.end(),
                                      [&](const ContentLayoutGroup &g) { return equalsIgnoreCase(g.root, root); });
            if (group == out.groups.end()) {
                const std::string own = slotName(layout.slots[k], lastPart(root));
                out.groups.push_back({root, static_cast<int>(k), own, {}});
            } else if (group->slots != static_cast<int>(k)) {
                reasons.push_back((root.empty() ? std::string("Its top") : root) + " is both a " +
                                  layout.slots[static_cast<size_t>(group->slots)].kind + " and a " +
                                  layout.slots[k].kind + ".");
                return;
            }
        }
    std::stable_sort(
        out.groups.begin(), out.groups.end(),
        [](const ContentLayoutGroup &a, const ContentLayoutGroup &b) { return toLower(a.root) < toLower(b.root); });
    for (const auto &name : names) {
        ContentLayoutGroup *in = nullptr;
        for (auto &group : out.groups)
            if (inFolder(name, group.root) && (!in || group.root.size() > in->root.size()))
                in = &group;
        if (in && !in->root.empty())
            in->files.push_back(name);
        else if (isReadme(name))
            out.readmes.push_back(name);
        else if (in)
            in->files.push_back(name);
        else
            strays.push_back(name);
    }
}

std::string kinds(const ContentLayout &layout) {
    std::string out;
    for (size_t k = 0; k < layout.slots.size(); ++k)
        out += std::string(k == 0                         ? ""
                           : k + 1 == layout.slots.size() ? " or "
                                                          : ", ") +
               "a " + layout.slots[k].kind + " (a folder with " + layout.slots[k].marker + ")";
    return out;
}

} // namespace

ContentLayoutCheck checkContentLayout(const ContentLayout &layout, const std::vector<std::string> &names) {
    ContentLayoutCheck out;
    if (names.empty()) {
        out.reasons.emplace_back("It has no files.");
        return out;
    }
    std::vector<std::string> programs;
    std::vector<std::string> packages;
    for (const auto &name : names) {
        const std::string ext = extension(name);
        if (oneOf(ext, kPrograms))
            programs.push_back(name);
        else if (oneOf(ext, kPackages))
            packages.push_back(name);
    }
    if (!programs.empty())
        out.reasons.push_back("It has programs in it (" + listed(programs) +
                              "). Reluva never runs a mod's programs, so what they would do to the game isn't done.");
    if (!packages.empty())
        out.reasons.push_back("It has other packages in it (" + listed(packages) +
                              "), whose files aren't where the game can read them until they're unpacked.");
    if (!out.reasons.empty())
        return out;

    ContentLayoutCheck found;
    std::vector<std::string> strays;
    rootGroups(layout, names, found, strays);
    if (found.groups.empty()) {
        found = {};
        strays.clear();
        slotGroups(layout, names, found, strays, out.reasons);
        if (!out.reasons.empty())
            return out;
    }
    if (found.groups.empty()) {
        std::string folders;
        for (size_t i = 0; i < layout.folders.size(); ++i)
            folders += (i ? ", " : "") + layout.folders[i];
        std::string files;
        for (size_t i = 0; i < layout.files.size(); ++i)
            files += (i ? ", " : "") + layout.files[i];
        out.reasons.push_back("None of its files is in " + layout.game + "'s folders (" + folders + ")" +
                              (files.empty() ? std::string() : " or one of its own at its top (" + files + ")") +
                              (layout.slots.empty() ? std::string() : ", and none of them is " + kinds(layout)) + ".");
        return out;
    }
    if (!strays.empty()) {
        out.reasons.push_back("Where some of its files go can't be told (" + listed(strays) + ").");
        return out;
    }
    found.verdict = found.groups.size() == 1 && found.groups.front().slots < 0 ? ContentLayoutVerdict::kAsIs
                                                                               : ContentLayoutVerdict::kChoose;
    found.alternatives = found.groups.size() > 1 && found.groups.front().slots < 0;
    return found;
}

Error placeContentPackage(const ContentLayout &layout, const ContentLayoutCheck &check,
                          const std::vector<ContentLayoutChoice> &choices, std::map<std::string, std::string> &out) {
    if (check.verdict == ContentLayoutVerdict::kManual) {
        std::string why;
        for (const auto &reason : check.reasons)
            why += " " + reason;
        return Error::fail("It can't be installed automatically." + why);
    }
    const bool choosing = check.verdict == ContentLayoutVerdict::kChoose;
    if (choosing && choices.size() != check.groups.size())
        return Error::fail("Each part of it needs a choice");
    std::map<std::string, std::string> placed;
    std::set<std::string> slotsTaken;
    size_t taken = 0;
    for (size_t i = 0; i < check.groups.size(); ++i) {
        const auto &group = check.groups[i];
        if (choosing && !choices[i].take)
            continue;
        ++taken;
        std::string to;
        if (group.slots >= 0) {
            const auto &slots = layout.slots.at(static_cast<size_t>(group.slots));
            const std::string slot = slotName(slots, choices[i].slot);
            if (slot.empty())
                return Error::fail(choices[i].slot.empty() ? "Each " + slots.kind + " taken needs a name"
                                   : slots.added           ? "\"" + choices[i].slot + "\" can't be a " + slots.kind +
                                                       ": use up to 32 letters, digits, - and _"
                                                 : "\"" + choices[i].slot + "\" isn't one of the game's " + slots.kind +
                                                       "s, which only these can replace");
            if (!slotsTaken.insert(toLower(slot)).second)
                return Error::fail("Two " + slots.kind + "s can't both be " + slot);
            to = slots.folder + "/" + slot + "/";
        }
        for (const auto &file : group.files)
            placed[file] = to + (group.root.empty() ? file : file.substr(group.root.size() + 1));
    }
    if (taken == 0)
        return Error::fail("None of it is chosen to go in");
    if (check.alternatives && taken > 1)
        return Error::fail("Only one of the ways to lay it out can be chosen");
    for (const auto &readme : check.readmes)
        placed[readme] = std::string(kContentReadmeFolder) + "/" + readme;
    out = std::move(placed);
    return Error::success();
}

} // namespace reluva
