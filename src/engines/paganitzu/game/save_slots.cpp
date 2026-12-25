// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/game/save_slots.h"

#include "common/fs.h"
#include "common/save_replace.h"
#include "common/stream.h"

#include <cstdint>
#include <vector>

namespace reluva::paganitzu {

std::string SaveSlots::fileName(int slot) const {
    return "P" + std::to_string(_part) + "_GAME" + std::to_string(slot) + ".SAV";
}

std::optional<std::filesystem::path> SaveSlots::find(int slot) const {
    for (const std::filesystem::path &folder : {_saves, _game})
        if (!folder.empty())
            if (auto file = fs::findFile(folder, fileName(slot)))
                return file;
    return std::nullopt;
}

Error SaveSlots::load(int slot, PartState &out) const {
    const auto file = find(slot);
    std::vector<uint8_t> data;
    if (!file || !readFile(*file, data))
        return Error::fail(fileName(slot) + " can't be read");
    if (Error err = out.load(data))
        return Error::fail(fileName(slot) + " " + err.message);
    return Error::success();
}

Error SaveSlots::save(int slot, const PartState &state) const {
    // Over a file of that name in other letters, where the folder tells them apart.
    const auto file = fs::findFile(_saves, fileName(slot));
    return replaceSaveFile(file.value_or(_saves / fileName(slot)), state.save())
               ? Error::success()
               : Error::fail(fileName(slot) + " can't be written");
}

} // namespace reluva::paganitzu
