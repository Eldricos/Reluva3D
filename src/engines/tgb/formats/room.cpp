// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/formats/room.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <system_error>
#include <utility>

namespace reluva::tgb {

namespace {

const std::string kRooms = "ghost_hunter/data/rooms/";
const std::string kDatablocks = kRooms + "datablocks";

Error readObjects(const std::filesystem::path &game, const std::string &name, std::vector<WrittenObject> &out) {
    const auto path = fs::findFile(game, name);
    std::vector<uint8_t> file;
    if (!path || !readFile(*path, file))
        return Error::fail(name + " can't be read");
    CompiledScript script;
    std::vector<Instruction> code;
    if (Error err = script.read(file))
        return err;
    if (Error err = script.takeApart(code))
        return err;
    out = writtenObjects(code);
    return Error::success();
}

// The numbers in a field, apart by spaces.
std::vector<float> numbersIn(const std::string &text) {
    std::vector<float> numbers;
    const char *at = text.c_str();
    for (char *end = nullptr;; at = end) {
        const float value = std::strtof(at, &end);
        if (end == at)
            return numbers;
        numbers.push_back(value);
    }
}

float numberIn(const std::string &text) {
    const std::vector<float> numbers = numbersIn(text);
    return numbers.empty() ? 0 : numbers.front();
}

// A field that's a yes or no is written as 1 or 0.
bool isSet(const WrittenObject &object, const std::string &key, bool otherwise) {
    return object.fields.count(key) ? numberIn(object.field(key)) != 0 : otherwise;
}

Sprite makeSprite(const WrittenObject &object, const std::map<std::string, std::string> &pictures) {
    Sprite sprite;
    sprite.name = object.name;
    sprite.kind = object.field("class");
    sprite.imageMap = object.field("imagemap");
    const auto picture = pictures.find(fs::toLower(sprite.imageMap));
    if (picture != pictures.end())
        sprite.picture = picture->second;
    if (const std::vector<float> place = numbersIn(object.field("position")); place.size() == 2) {
        sprite.x = place[0];
        sprite.y = place[1];
    }
    if (const std::vector<float> size = numbersIn(object.field("size")); size.size() == 2) {
        sprite.width = size[0];
        sprite.height = size[1];
    }
    sprite.rotation = numberIn(object.field("rotation"));
    sprite.layer = int(numberIn(object.field("layer")));
    sprite.flipX = isSet(object, "flipx", false);
    sprite.flipY = isSet(object, "flipy", false);
    sprite.visible = isSet(object, "visible", true);
    sprite.usesMouse = isSet(object, "usemouseevents", false);
    const std::vector<float> outline = numbersIn(object.field("collisionpolylist"));
    for (size_t n = 0; n + 1 < outline.size(); n += 2)
        sprite.outline.push_back({outline[n], outline[n + 1]});
    return sprite;
}

} // namespace

std::string WrittenObject::field(const std::string &key, const std::string &otherwise) const {
    const auto found = fields.find(key);
    return found == fields.end() ? otherwise : found->second;
}

std::vector<WrittenObject> writtenObjects(const std::vector<Instruction> &code) {
    std::vector<WrittenObject> objects;
    std::vector<size_t> open;                          // those whose braces the code is in
    std::vector<std::optional<std::string>> arguments; // of the call or object being started
    std::optional<std::string> value;                  // the text last put on the stack, if it's written in the code
    std::string field;                                 // the new object's, that's set next
    for (const Instruction &instruction : code) {
        switch (instruction.op) {
        case Op::kStartCall:
            arguments.clear();
            value.reset();
            break;
        case Op::kText:
        case Op::kTaggedText:
        case Op::kName:
        case Op::kNumber:
            value = instruction.operands.front().text;
            break;
        case Op::kInteger:
            value = std::to_string(instruction.operands.front().code);
            break;
        case Op::kEndArgument:
            arguments.push_back(std::exchange(value, std::nullopt));
            break;
        case Op::kCreateObject: {
            WrittenObject object;
            if (!arguments.empty())
                object.className = arguments[0].value_or("");
            if (arguments.size() > 1)
                object.name = arguments[1].value_or("");
            open.push_back(objects.size());
            objects.push_back(std::move(object));
            break;
        }
        case Op::kFinishObject:
            if (!open.empty())
                open.pop_back();
            break;
        case Op::kNewObject:
            field.clear();
            break;
        case Op::kNextText:
        case Op::kPreviousText:
            break; // what's put aside while the field is chosen, and taken back
        case Op::kField:
            field = fs::toLower(instruction.operands.front().text);
            break;
        case Op::kIntegerToField:
        case Op::kNumberToField:
        case Op::kTextToField:
            if (!open.empty() && !field.empty() && value)
                objects[open.back()].fields[field] = *value;
            field.clear();
            break;
        default:
            // Anything else works a value out, or moves another into place.
            value.reset();
            field.clear();
            break;
        }
    }
    return objects;
}

Error Room::read(const std::filesystem::path &game, const std::string &roomName) {
    *this = {};
    name = roomName;
    std::map<std::string, std::string> pictures; // an image map's name, in lower case -> its file
    for (const std::string &file :
         {std::string("ghost_hunter/managed/datablocks.cs.dso"), kDatablocks + "/" + roomName + "_datablock.cs.dso"}) {
        std::vector<WrittenObject> objects;
        if (Error err = readObjects(game, file, objects))
            return err;
        for (const WrittenObject &object : objects)
            if (fs::toLower(object.className) == "t2dimagemapdatablock")
                pictures[fs::toLower(object.name)] = object.field("imagename");
    }
    std::vector<WrittenObject> objects;
    if (Error err = readObjects(game, kRooms + "init_" + roomName + ".cs.dso", objects))
        return err;
    for (const WrittenObject &object : objects)
        if (fs::toLower(object.className) == "t2dstaticsprite")
            sprites.push_back(makeSprite(object, pictures));
    std::stable_sort(sprites.begin(), sprites.end(),
                     [](const Sprite &a, const Sprite &b) { return a.layer > b.layer; });
    return Error::success();
}

std::vector<std::string> roomNames(const std::filesystem::path &game) {
    const std::string ending = "_datablock.cs.dso";
    std::vector<std::string> names;
    const auto folder = fs::findDirectory(game, kDatablocks);
    std::error_code ec;
    if (!folder)
        return names;
    for (const auto &entry : std::filesystem::directory_iterator(*folder, ec))
        if (const std::string file = fs::toLower(entry.path().filename().string()); file.ends_with(ending))
            names.push_back(file.substr(0, file.size() - ending.size()));
    std::stable_sort(names.begin(), names.end());
    return names;
}

} // namespace reluva::tgb
