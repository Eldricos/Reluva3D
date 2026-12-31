// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/lingo/movie_scripts.h"

#include "common/text.h"

#include <cstddef>
#include <utility>

namespace reluva::director {

const Handler *LoadedScript::handler(const std::string &name) const {
    if (!script)
        return nullptr;
    for (const Handler &each : script->handlers)
        if (text::equalsIgnoreCase(each.name, name))
            return &each;
    return nullptr;
}

Error MovieScripts::read(const Movie &movie) {
    _lists.clear();
    for (const Movie::LinkedCast &linked : movie.casts()) {
        auto list = std::make_shared<ScriptList>();
        if (Error err = list->read(linked.cast->file()))
            return Error::fail((linked.name.empty() ? "" : linked.name + " ") + err.message);
        _lists.push_back(std::move(list));
    }
    return Error::success();
}

LoadedScript MovieScripts::of(const Movie &movie, MemberRef member) const {
    const Member *found = movie.find(member).member;
    if (!found || found->script == 0 || member.cast < 1 || size_t(member.cast) > _lists.size())
        return {};
    const auto &list = _lists[size_t(member.cast) - 1];
    return {list, list->find(found->script)};
}

MovieScripts::Found MovieScripts::find(const std::string &name) const {
    for (const auto &list : _lists) {
        for (const Script &script : list->scripts()) {
            if (!script.isMovies)
                continue;
            const LoadedScript from = {list, &script};
            if (const Handler *handler = from.handler(name))
                return {from, handler};
        }
    }
    return {};
}

} // namespace reluva::director
