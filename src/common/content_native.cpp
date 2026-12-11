// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_native.h"

#include "common/fs.h"

#include <algorithm>
#include <set>

namespace reluva {

Error nativeContentFolderName(const ModInfo &, const std::filesystem::path &folder, std::string &name) {
    const auto u8 = folder.filename().u8string();
    if (u8.empty())
        return Error::fail("Mod folder has no name: " + folder.string());
    name.assign(u8.begin(), u8.end());
    return Error::success();
}

Error NativeContentBridge::bind(std::shared_ptr<const ContentSession> session, const NativeContentNamer &namer) {
    if (!session || !session->plan().valid())
        return Error::fail("Content plan has not been resolved");
    std::vector<NativeContentChoice> choices;
    std::set<std::string> names;
    for (const auto &mod : session->plan().availableNativeMods()) {
        NativeContentChoice choice{mod.id, {}, {}, session->folder(mod.id)};
        if (Error e = namer(mod, choice.folder, choice.nativeName))
            return Error::fail((mod.name.empty() ? mod.id : mod.name) + ": " + e.message);
        if (choice.nativeName.empty())
            return Error::fail("No native name for " + (mod.name.empty() ? mod.id : mod.name));
        // The game could only ever reach one of them.
        if (!names.insert(fs::toLower(choice.nativeName)).second)
            return Error::fail("Two native mods are both called " + choice.nativeName);
        choice.title = mod.name.empty() ? choice.nativeName : mod.name;
        choices.push_back(std::move(choice));
    }
    _session = std::move(session);
    _choices = std::move(choices);
    return Error::success();
}

std::string NativeContentBridge::current() const {
    if (!_session)
        return {};
    const auto &id = _session->plan().nativeMod();
    const auto it = std::find_if(_choices.begin(), _choices.end(), [&](const auto &c) { return c.localId == id; });
    return it == _choices.end() ? std::string() : it->nativeName;
}

const NativeContentChoice *NativeContentBridge::find(std::string_view nativeName) const {
    const auto wanted = fs::toLower(nativeName);
    const auto it = std::find_if(_choices.begin(), _choices.end(),
                                 [&](const auto &choice) { return fs::toLower(choice.nativeName) == wanted; });
    return it == _choices.end() ? nullptr : &*it;
}

bool NativeContentBridge::allows(std::string_view nativeName) const {
    if (!_session)
        return false;
    if (nativeName.empty())
        return _session->plan().allowsNative("");
    return find(nativeName) != nullptr;
}

Error NativeContentBridge::select(std::string_view nativeName, ReviewFailure *failure) {
    if (failure)
        *failure = {};
    if (!_session)
        return Error::fail("No content session governs this game's mods");
    std::string localId;
    if (!nativeName.empty()) {
        const auto *choice = find(nativeName);
        if (!choice)
            return Error::fail("Not one of this profile's mods: " + std::string(nativeName));
        localId = choice->localId;
    }
    auto next = std::make_shared<ContentSession>();
    if (Error e = _session->selectNative(localId, *next, failure))
        return e;
    _session = std::move(next);
    return Error::success();
}

} // namespace reluva
