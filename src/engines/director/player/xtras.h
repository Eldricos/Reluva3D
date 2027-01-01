// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/director/player/dialogs.h"
#include "engines/director/player/library.h"

#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::director {

/**
 * What scripts use of two of Macromedia's Xtras
 * (docs/engines/director/systems/lingo.md#xtras): FileIO's boxes for a
 * file to open and a name to save by, and MUI's messages.
 */
class Xtras : public ScriptLibrary {
public:
    /**
     * @param stage What the boxes are drawn over.
     * @param saves Where files are saved; it needn't be there yet.
     * @param game Whose files can be opened too.
     */
    Xtras(Dialogs &dialogs, std::function<const Surface &()> stage, std::filesystem::path saves,
          std::filesystem::path game)
        : _dialogs(dialogs), _stage(std::move(stage)), _saves(std::move(saves)), _game(std::move(game)) {}

    /** The file that the next box to open one gives, without being shown. */
    void answer(std::string file) { _answer = std::move(file); }

    bool call(const std::string &name, std::vector<Value> &arguments, Value &result) override;

private:
    struct Named;
    struct FileIO;
    struct Messages;

    Value make(const std::vector<Value> &arguments);
    std::string save(const FileIO &object, const std::string &title, const std::string &name);
    std::string open(const FileIO &object);
    int alert(const PropertyList &settings);

    Dialogs &_dialogs;
    std::function<const Surface &()> _stage;
    std::filesystem::path _saves;
    std::filesystem::path _game;
    std::string _answer;
};

} // namespace reluva::director
