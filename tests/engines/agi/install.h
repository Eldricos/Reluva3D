// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// AGI games made up for tests: scripts, volumes and directories, in bytes of
// our own.

#include "engines/agi/formats/resources.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

inline void addLE16(Bytes &out, size_t value) {
    out.push_back(uint8_t(value));
    out.push_back(uint8_t(value >> 8));
}

/** A logic resource of `code` and `messages`; an empty message is left out, as a number the script doesn't have. */
inline Bytes makeLogic(const Bytes &code, const std::vector<std::string> &messages) {
    Bytes text;
    std::vector<size_t> offsets;
    const size_t tableSize = (messages.size() + 1) * 2;
    for (const std::string &message : messages) {
        offsets.push_back(message.empty() ? 0 : tableSize + text.size());
        if (message.empty())
            continue;
        text.insert(text.end(), message.begin(), message.end());
        text.push_back(0);
    }
    constexpr std::string_view kKey = "Avis Durgan";
    for (size_t i = 0; i < text.size(); ++i)
        text[i] = uint8_t(text[i] ^ uint8_t(kKey[i % kKey.size()]));

    Bytes out;
    addLE16(out, code.size());
    out.insert(out.end(), code.begin(), code.end());
    out.push_back(uint8_t(messages.size()));
    addLE16(out, tableSize + text.size());
    for (const size_t offset : offsets)
        addLE16(out, offset);
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

/**
 * A view of two loops with the same data, one 3x2 cel stored for the first
 * and turned round for the second, and a description after it.
 */
inline Bytes makeTwoWayView(uint8_t flags = 0x82) {
    Bytes out = {1, 1, 2, 0, 0};
    addLE16(out, 9);
    addLE16(out, 9);
    out.insert(out.end(), {1, 3, 0});                             // the loop: one cel, just after
    out.insert(out.end(), {3, 2, flags, 0x51, 0x72, 0, 0x41, 0}); // a full row, and one that ends early
    out[3] = uint8_t(out.size());
    out.insert(out.end(), {'A', ' ', 'c', 'u', 'p', 0});
    return out;
}

/** A sound of one tone, two silent parts that are the same bytes, and one burst of noise. */
inline Bytes makeSound() {
    Bytes out;
    addLE16(out, 8);
    addLE16(out, 18);
    addLE16(out, 18);
    addLE16(out, 20);
    out.insert(out.end(), {0x2c, 1, 0x0f, 0x8e, 0x93}); // 300 ticks, divisor 254
    out.insert(out.end(), {10, 0, 0, 0x80, 0x9f});
    out.insert(out.end(), {0xff, 0xff});
    out.insert(out.end(), {5, 0, 0, 0xe6, 0xf0});
    out.insert(out.end(), {0xff, 0xff});
    return out;
}

/** An AGI game being made up: resources put in volumes, listed in directories. */
class AgiGame {
public:
    /** Adds a resource to a volume's end; the numbers of its kind skipped so far are listed as not there. */
    void add(agi::ResourceType type, size_t number, int volume, const Bytes &data) {
        Bytes &directory = _directories[size_t(type)];
        if (directory.size() < (number + 1) * 3)
            directory.resize((number + 1) * 3, 0xff);
        if (_volumes.size() <= size_t(volume))
            _volumes.resize(size_t(volume) + 1);
        Bytes &out = _volumes[size_t(volume)];
        const size_t offset = out.size();
        directory[number * 3] = uint8_t(size_t(volume) << 4 | offset >> 16);
        directory[number * 3 + 1] = uint8_t(offset >> 8);
        directory[number * 3 + 2] = uint8_t(offset);
        out.insert(out.end(), {0x12, 0x34, uint8_t(volume)});
        addLE16(out, data.size());
        out.insert(out.end(), data.begin(), data.end());
    }

    /** Writes the game to `dir`, with an empty object list and word list. */
    void write(const std::filesystem::path &dir) const {
        std::filesystem::create_directories(dir);
        for (const agi::ResourceType type : agi::kResourceTypes)
            writeFile(dir / agi::directoryName(type), _directories[size_t(type)]);
        for (size_t i = 0; i < _volumes.size(); ++i)
            writeFile(dir / agi::volumeName(int(i)), _volumes[i]);
        writeFile(dir / "object", Bytes(3));
        writeFile(dir / "words.tok", Bytes(52));
    }

private:
    static void writeFile(const std::filesystem::path &path, const Bytes &data) {
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    }

    std::array<Bytes, agi::kResourceTypes.size()> _directories;
    std::vector<Bytes> _volumes;
};

/** A game in three volumes whose first script calls it `name`, as "MG" is Mixed-Up Mother Goose. */
inline AgiGame madeUpGame(const std::string &name) {
    using agi::ResourceType;
    AgiGame game;
    game.add(ResourceType::kLogic, 0, 0, makeLogic({0}, {name, "", "Made up for a test."}));
    game.add(ResourceType::kLogic, 3, 1, makeLogic({0}, {}));
    game.add(ResourceType::kPicture, 1, 1, Bytes(40, 0xff));
    game.add(ResourceType::kView, 2, 2, Bytes(300, 1));
    game.add(ResourceType::kSound, 0, 2, Bytes(20, 2));
    return game;
}

} // namespace reluva::test
