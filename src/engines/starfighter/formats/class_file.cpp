// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/class_file.h"

#include "common/text.h"
#include "engines/starfighter/formats/data_reader.h"

namespace reluva::starfighter {

namespace {

const std::string_view kNul("\0", 1);

// The types a setting's value is stored as; the byte after goes with each.
enum : uint16_t { kWhole = 1, kFloat = 2, kText = 3, kBool = 4 };

bool readLevel(DataReader &in, ClassFile::Level &level) {
    for (size_t left = in.byte(); left > 0; --left) {
        ClassFile::Setting setting;
        setting.name = in.textTo(kNul);
        const uint16_t type = in.word();
        in.byte();
        switch (type) {
        case kWhole:
            setting.value = int32_t(in.dword());
            break;
        case kFloat:
            setting.value = in.number();
            break;
        case kText:
            setting.value = in.textTo(kNul);
            break;
        case kBool:
            setting.value = in.byte() != 0;
            break;
        default:
            return false;
        }
        if (!in.ok())
            return false;
        level.settings.push_back(std::move(setting));
    }
    return true;
}

} // namespace

std::string ClassFile::Setting::shown() const {
    if (const float *f = std::get_if<float>(&value))
        return text::format("%g", double(*f));
    if (const int32_t *i = std::get_if<int32_t>(&value))
        return std::to_string(*i);
    if (const bool *b = std::get_if<bool>(&value))
        return *b ? "true" : "false";
    return std::get<std::string>(value);
}

Error readClassFile(std::span<const uint8_t> data, ClassFile &out) {
    out = {};
    DataReader in(data);
    const std::string mark = in.textTo(kNul);
    const uint32_t kind = in.dword();
    if (mark != "LucasArts Class File" || (kind != 0x0100041a && kind != 0x0200041a))
        return Error::fail("isn't a LucasArts class file");
    const Error damaged = Error::fail("the class file is damaged");
    ClassFile made;
    made.weapon = kind == 0x0200041a;
    made.name = in.textTo(kNul);
    made.parent = in.textTo(kNul);
    if (made.weapon) {
        made.levels = {{"weapon", {}}, {"projectile", {}}};
        for (ClassFile::Level &level : made.levels)
            if (!readLevel(in, level))
                return damaged;
    } else {
        made.model = in.textTo(kNul);
        for (size_t left = in.byte(); left > 0; --left) {
            ClassFile::Level level;
            level.name = in.textTo(kNul);
            if (!readLevel(in, level))
                return damaged;
            made.levels.push_back(std::move(level));
        }
        for (size_t groups = in.byte(); groups > 0; --groups) {
            const std::string group = in.textTo(kNul);
            for (size_t left = in.byte(); left > 0; --left) {
                ClassFile::Weapon weapon;
                weapon.group = group;
                weapon.name = in.textTo(kNul);
                weapon.weaponClass = in.textTo(kNul);
                weapon.mount = in.textTo(kNul);
                made.weapons.push_back(std::move(weapon));
            }
        }
        // 0 in every file.
        in.byte();
    }
    if (!in.finished())
        return damaged;
    out = std::move(made);
    return Error::success();
}

} // namespace reluva::starfighter
