// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/player/xtras.h"

#include "common/fs.h"
#include "common/text.h"

#include <algorithm>
#include <cstddef>
#include <system_error>
#include <utility>

namespace reluva::director {

/** `xtra("...")`, from which `new` makes an object. */
struct Xtras::Named : Object {
    std::string name;
};
struct Xtras::FileIO : Object {
    std::string extension; ///< of the files it is for, with its full stop
};
struct Xtras::Messages : Object {};

namespace {

/** Adds the names of a folder's files of an extension, without it, after the `names` there are; each once. */
void addNames(const std::filesystem::path &folder, const std::string &extension, std::vector<std::string> &names) {
    const size_t before = names.size();
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (name.size() <= extension.size() ||
            !text::equalsIgnoreCase(name.substr(name.size() - extension.size()), extension))
            continue;
        const std::string stem = name.substr(0, name.size() - extension.size());
        if (std::none_of(names.begin(), names.end(),
                         [&](const std::string &each) { return text::equalsIgnoreCase(each, stem); }))
            names.push_back(stem);
    }
    std::stable_sort(names.begin() + ptrdiff_t(before), names.end(), fs::windowsNameLess);
}

} // namespace

bool Xtras::call(const std::string &name, std::vector<Value> &arguments, Value &result) {
    if (name == "xtra") {
        auto named = std::make_shared<Named>();
        named->name = arguments.empty() ? "" : arguments[0].text();
        result = std::shared_ptr<Object>(named);
        return true;
    }
    if (name == "new") {
        result = make(arguments);
        return !result.isVoid();
    }
    const auto file = arguments.empty() ? nullptr : arguments[0].object<FileIO>();
    const auto messages = arguments.empty() ? nullptr : arguments[0].object<Messages>();
    const auto textAt = [&](size_t at) { return at < arguments.size() ? arguments[at].text() : std::string(); };
    if (file && name == "setfiltermask") {
        // "Battlegammon files (*.bbg),*.bbg": what is listed is after the last star.
        const std::string mask = textAt(1);
        file->extension = mask.substr(std::min(mask.size(), mask.rfind('*') + 1));
    } else if (file && name == "displaysave") {
        result = save(*file, textAt(1), textAt(2));
    } else if (file && name == "displayopen") {
        result = open(*file);
    } else if (messages && name == "alert" && arguments.size() > 1 &&
               arguments[1].as<std::shared_ptr<PropertyList>>()) {
        result = alert(**arguments[1].as<std::shared_ptr<PropertyList>>());
    } else {
        return false;
    }
    return true;
}

Value Xtras::make(const std::vector<Value> &arguments) {
    const auto named = arguments.empty() ? nullptr : arguments[0].object<Named>();
    if (!named)
        return {};
    if (text::equalsIgnoreCase(named->name, "fileio"))
        return std::shared_ptr<Object>(std::make_shared<FileIO>());
    if (text::equalsIgnoreCase(named->name, "MUI"))
        return std::shared_ptr<Object>(std::make_shared<Messages>());
    return {};
}

std::string Xtras::save(const FileIO &object, const std::string &title, const std::string &name) {
    std::vector<std::string> names;
    addNames(_saves, object.extension, names);
    std::optional<std::string> chosen = _dialogs.write(_stage(), title, name, names);
    while (chosen && fs::findFile(_saves, *chosen + object.extension)) {
        const std::string question = *chosen + object.extension + " is already there. Replace it?";
        if (_dialogs.ask(_stage(), title, question, {"Yes", "No"}) == 1)
            break;
        chosen = _dialogs.write(_stage(), title, *chosen, names);
    }
    return chosen ? *chosen + object.extension : std::string();
}

std::string Xtras::open(const FileIO &object) {
    if (!_answer.empty())
        return std::exchange(_answer, {});
    std::vector<std::string> names;
    addNames(_saves, object.extension, names);
    addNames(_game, object.extension, names);
    const std::optional<size_t> chosen = _dialogs.choose(_stage(), "Open", names);
    return chosen ? names[*chosen] + object.extension : std::string();
}

int Xtras::alert(const PropertyList &settings) {
    const auto setting = [&](const char *name) {
        const Value *found = settings.find(name);
        return found ? found->text() : std::string();
    };
    const bool asks = text::equalsIgnoreCase(setting("buttons"), "YesNo");
    return _dialogs.ask(_stage(), setting("title"), setting("message"),
                        asks ? std::vector<std::string>{"Yes", "No"} : std::vector<std::string>{"OK"});
}

} // namespace reluva::director
