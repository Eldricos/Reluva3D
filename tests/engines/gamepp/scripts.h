// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Words of the game's script language, and an archive of made-up objects
// to run (docs/engines/gamepp/formats/code-bin.md).

#include "engines/gamepp/formats/rpk.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/script/templates.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/made_up_data.h"

#include <bit>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

using Words = std::vector<uint32_t>;

/** Parts of a line, 3 words each. */
///@{
inline Words part(uint32_t library, uint32_t which, uint32_t member = 0) {
    return {which << 16 | library, member << 16, 0xffffffff};
}
inline Words variable(uint32_t name, uint32_t member = 0) {
    return part(gamepp::kVariable, name, member);
}
inline Words structure(uint32_t name, uint32_t member = 0) {
    return part(gamepp::kStructure, name, member);
}
inline Words number(int32_t n) {
    return {gamepp::kInt << 16 | gamepp::kValue, uint32_t(n), 0xffffffff};
}
inline Words number(float n) {
    return {gamepp::kFloat << 16 | gamepp::kValue, std::bit_cast<uint32_t>(n), 0xffffffff};
}
inline Words argument(uint32_t n) {
    return {n << 16 | gamepp::kMessageArgument, 0, 0};
}
///@}
inline Words operation(uint32_t type, uint32_t which) {
    return {type << 16 | which};
}

inline Words join(std::initializer_list<Words> pieces) {
    Words out;
    for (const Words &p : pieces)
        out.insert(out.end(), p.begin(), p.end());
    return out;
}

/** A Set line: an Int's operator with one part after it. */
inline MadeUpLine setInt(const Words &to, uint32_t which, const Words &from) {
    return {gamepp::kSet, join({to, operation(gamepp::kInt, which), from, operation(gamepp::kInt, 0xa)})};
}

/** An object of the made-up game. */
struct MadeUpObject {
    std::string folder;
    std::string properties; ///< Its info.pro.
    MadeUpScript script;
};

/** A property of an info.pro, with one line. */
inline std::string property(const std::string &name, const std::string &value) {
    return name + " 1 1\r\n" + value + "\r\n";
}

/** The objects in an archive of their own, and a machine to run them. */
class ScriptWorld {
public:
    ScriptWorld(const std::filesystem::path &dir, const std::vector<MadeUpObject> &objects) {
        std::vector<MadeUpFile> files;
        for (const MadeUpObject &o : objects) {
            const Bytes code = makeScript(o.script);
            files.emplace_back(o.folder + "/info.pro", o.properties);
            files.emplace_back(o.folder + "/code.bin", std::string(code.begin(), code.end()));
        }
        const std::filesystem::path file = dir / "world.rpk";
        const std::vector<uint8_t> data = makeRpk(files);
        writeFile(file, data);
        failed = bool(archive.open(file)) || bool(templates.open(archive));
        machine = std::make_unique<gamepp::ScriptMachine>(templates);
    }

    /** An object's Int, or the word of another type at its start. */
    uint32_t value(const gamepp::ScriptObject &object, const std::string &name, uint32_t type = gamepp::kInt,
                   uint32_t kind = gamepp::kVariable, uint32_t word = 0) const {
        const gamepp::ScriptSlot *slot = object.is->slot(kind, type, name);
        return slot ? object.data[slot->offset + word] : 0xdeadbeef;
    }

    gamepp::RpkArchive archive;
    gamepp::ScriptTemplates templates;
    std::unique_ptr<gamepp::ScriptMachine> machine;
    bool failed = false;
};

} // namespace reluva::test
