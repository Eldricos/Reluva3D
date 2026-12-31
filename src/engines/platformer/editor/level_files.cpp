// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/level_files.h"

#include "common/text.h"
#include "engines/platformer/game/objects.h"

#include <set>
#include <utility>

namespace reluva::platformer {

namespace {

// A gate's Also Needs with each name of `from` changed: its spaces and commas kept as they were.
int renameInList(std::string &list, std::string_view from, const std::string &to) {
    std::string out;
    int changed = 0;
    size_t at = 0;
    while (at < list.size()) {
        const size_t end = std::min(list.find_first_of(" ,", at), list.size());
        if (end == at) {
            out += list[at++];
            continue;
        }
        const std::string name = list.substr(at, end - at);
        if (sameLevelFile(name, from)) {
            out += to;
            ++changed;
        } else {
            out += name;
        }
        at = end;
    }
    list = std::move(out);
    return changed;
}

// Each of an object's properties that names a level file: its kLevel ones, and a gate's or blocker's Also Needs.
template<typename Visit>
void eachLevelName(LevelObject &o, Visit visit) {
    const ObjectSpec *spec = findObjectSpec(o.type);
    if (!spec)
        return;
    for (const PropSpec &prop : spec->props)
        if (const auto it = o.props.find(prop.key); it != o.props.end() && prop.kind == PropKind::kLevel)
            visit(prop, it->second, false);
    if (const auto it = o.props.find("needs"); it != o.props.end() && (o.type == "gate" || o.type == "blocker"))
        visit(*findPropSpec(*spec, "needs"), it->second, true);
}

} // namespace

bool sameLevelFile(std::string_view a, std::string_view b) {
    return text::toLower(a) == text::toLower(b);
}

std::vector<std::string> levelNamesIn(const Level &level, std::string_view file) {
    std::vector<std::string> found;
    if (!level.next.empty() && sameLevelFile(level.next, file))
        found.emplace_back("next");
    for (LevelObject o : level.objects)
        eachLevelName(o, [&](const PropSpec &prop, std::string &value, bool list) {
            std::string copy = value;
            if (list ? renameInList(copy, file, "") > 0 : sameLevelFile(value, file)) {
                const ObjectSpec *spec = findObjectSpec(o.type);
                found.push_back(text::format("%s at %d, %d: %s", spec->label, o.x, o.y, prop.label));
            }
        });
    return found;
}

int renameLevelIn(Level &level, std::string_view from, const std::string &to) {
    int changed = 0;
    if (!level.next.empty() && sameLevelFile(level.next, from)) {
        level.next = to;
        ++changed;
    }
    for (LevelObject &o : level.objects)
        eachLevelName(o, [&](const PropSpec &, std::string &value, bool list) {
            if (list) {
                changed += renameInList(value, from, to);
            } else if (sameLevelFile(value, from)) {
                value = to;
                ++changed;
            }
        });
    return changed;
}

std::vector<int> startedIn(const Project &project, std::string_view file, const std::string &folder) {
    std::vector<int> out;
    if (project.episodes.empty()) {
        if (sameLevelFile(project.start, file) && sameLevelFile(folder, kLevelsFolder))
            out.push_back(-1);
        return out;
    }
    for (size_t i = 0; i < project.episodes.size(); ++i) {
        const Episode &e = project.episodes[i];
        if (sameLevelFile(levelsFolder(project, int(i)), folder) &&
            sameLevelFile(e.start.empty() ? project.start : e.start, file))
            out.push_back(int(i));
    }
    return out;
}

int renameLevelIn(Project &project, std::string_view from, const std::string &to, const std::string &folder) {
    const std::vector<int> started = startedIn(project, from, folder);
    for (const int i : started)
        (i < 0 ? project.start : project.episodes[size_t(i)].start) = to;
    return int(started.size());
}

int renameLevelIn(Progress &progress, std::string_view from, const std::string &to) {
    int changed = 0;
    for (std::string *name : {&progress.map, &progress.level})
        if (!name->empty() && sameLevelFile(*name, from)) {
            *name = to;
            ++changed;
        }
    std::set<std::string> done;
    for (const std::string &name : progress.done) {
        const bool same = sameLevelFile(name, from);
        done.insert(same ? to : name);
        changed += same ? 1 : 0;
    }
    progress.done = std::move(done);
    // A goal item is "<file>#<x>,<y>".
    std::set<std::string> taken;
    for (const std::string &item : progress.taken) {
        const size_t hash = item.find('#');
        const bool same = hash != std::string::npos && sameLevelFile(std::string_view(item).substr(0, hash), from);
        taken.insert(same ? to + item.substr(hash) : item);
        changed += same ? 1 : 0;
    }
    progress.taken = std::move(taken);
    return changed;
}

int renameLinksIn(Level &level, std::string_view from, const std::string &to) {
    int changed = 0;
    for (LevelObject &o : level.objects) {
        const ObjectSpec *spec = findObjectSpec(o.type);
        if (!spec)
            continue;
        for (const PropSpec &prop : spec->props)
            if (const auto it = o.props.find(prop.key);
                prop.kind == PropKind::kLink && it != o.props.end() && it->second == from) {
                it->second = to;
                ++changed;
            }
    }
    return changed;
}

int renameArrivalsIn(Level &level, std::string_view toLevel, std::string_view from, const std::string &to) {
    int changed = 0;
    for (LevelObject &o : level.objects) {
        const std::string leads = o.prop("to");
        // An exit that leads nowhere of its own goes back to the map, which may be this one.
        if (o.type != "exit" || o.prop("arrive") != from || !(leads.empty() || sameLevelFile(leads, toLevel)))
            continue;
        o.props["arrive"] = to;
        ++changed;
    }
    return changed;
}

} // namespace reluva::platformer
