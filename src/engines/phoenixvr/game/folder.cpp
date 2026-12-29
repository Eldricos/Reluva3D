// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/folder.h"

#include "common/content_folders.h"

#include <utility>

namespace reluva::phoenixvr {

Folder::Folder(std::filesystem::path release) : Folder(std::move(release), {}) {
}

Folder::Folder(std::filesystem::path release, std::vector<ContentFolderLayer> layers)
    : _base(std::make_shared<const Base>(Base{std::move(release), std::move(layers)})) {
}

Folder Folder::in(std::string_view relative) const {
    Folder out = *this;
    std::string name(relative);
    while (!name.empty() && (name.back() == '/' || name.back() == '\\'))
        name.pop_back();
    if (!name.empty())
        out._relative = _relative.empty() ? name : _relative + "/" + name;
    return out;
}

std::optional<std::filesystem::path> Folder::find(std::string_view name) const {
    if (!_base)
        return std::nullopt;
    const std::string relative = _relative.empty() ? std::string(name) : _relative + "/" + std::string(name);
    auto found = findLayeredPath(_base->release, _base->layers, relative);
    if (found && _base->found)
        _base->found(*found);
    return found;
}

void Folder::watch(std::function<void(const std::filesystem::path &)> found) const {
    if (_base)
        _base->found = std::move(found);
}

std::filesystem::path Folder::releasePath() const {
    if (!_base)
        return {};
    return _relative.empty() ? _base->release : _base->release / _relative;
}

} // namespace reluva::phoenixvr
