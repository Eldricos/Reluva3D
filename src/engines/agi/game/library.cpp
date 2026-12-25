// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/library.h"

#include <map>

namespace reluva::agi {

Error parseScript(std::span<const uint8_t> resource, Script &out) {
    if (Error err = parseLogic(resource, out.logic))
        return err;
    if (Error err = parseCode(out.logic.code, out.code))
        return err;
    std::map<size_t, size_t> places;
    for (size_t i = 0; i < out.code.size(); ++i)
        places[out.code[i].offset] = i;
    for (const Instruction &instruction : out.code) {
        const bool goes = instruction.kind != Instruction::Kind::kAction;
        out.targets.push_back(goes ? places.at(instruction.target) : 0);
    }
    return Error::success();
}

template<typename T, typename Parse>
Error Library::put(Shelf<T> &shelf, uint8_t number, std::span<const uint8_t> data, Parse parse) {
    if (shelf.contains(number))
        return Error::success();
    const auto made = std::make_shared<T>();
    if (Error err = parse(data, *made))
        return err;
    shelf[number] = made;
    return Error::success();
}

Error Library::load(ResourceType type, uint8_t number) {
    bool &loaded = _loaded[size_t(type)][number];
    if (loaded)
        return Error::success();
    std::span<const uint8_t> data;
    if (Error err = _resources.find(type, number, data))
        return err;
    Error err;
    switch (type) {
    case ResourceType::kLogic:
        err = put(_scripts, number, data, parseScript);
        break;
    case ResourceType::kPicture:
        err = put(_pictures, number, data, parsePicture);
        break;
    case ResourceType::kView:
        err = put(_views, number, data, parseView);
        break;
    case ResourceType::kSound:
        err = put(_sounds, number, data, parseSound);
        break;
    }
    if (err)
        return Error::fail(std::string(resourceTypeName(type)) + " " + std::to_string(number) + ": " + err.message);
    loaded = true;
    return Error::success();
}

std::vector<uint8_t> Library::loadedOf(ResourceType type) const {
    std::vector<uint8_t> numbers;
    const auto &loaded = _loaded[size_t(type)];
    for (size_t number = 0; number < loaded.size(); ++number)
        if (loaded[number])
            numbers.push_back(uint8_t(number));
    return numbers;
}

void Library::unloadAll() {
    const bool main = loaded(ResourceType::kLogic, 0);
    _loaded = {};
    _loaded[size_t(ResourceType::kLogic)][0] = main;
}

} // namespace reluva::agi
