// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/game/saves.h"

#include "common/fs.h"
#include "common/stream.h"

#include <charconv>
#include <cstdio>
#include <sstream>

namespace reluva::stacademy {

namespace {

// The variables' types, without the bit 0x800 (0x41078a).
constexpr uint16_t kTypeMask = 0xf7ff;
constexpr uint16_t kString = 0x9001;
constexpr uint16_t kFloat = 0xa001;
constexpr uint16_t kInteger = 0xc001;

// The slots its page saves to; 99 is the one a new game writes by itself.
constexpr int kLastSlot = 98;

constexpr const char *kEmptyName = "-------empty-------";

// A cursor over a save's bytes, which stays failed once it runs out.
class Reader {
public:
    explicit Reader(const std::vector<uint8_t> &bytes) : _bytes(bytes) {}

    uint32_t number(size_t size) {
        uint32_t value = 0;
        if (_bytes.size() - _at < size)
            _failed = true;
        for (size_t i = 0; i < size && !_failed; ++i)
            value |= uint32_t(_bytes[_at++]) << (8 * i);
        return value;
    }
    // Its length counts the zero that ends it.
    void text() {
        const uint32_t size = number(4);
        if (_failed || size == 0 || _bytes.size() - _at < size || _bytes[_at + size - 1] != 0) {
            _failed = true;
            return;
        }
        _at += size;
    }
    bool failed() const { return _failed; }
    bool finished() const { return !_failed && _at == _bytes.size(); }

private:
    const std::vector<uint8_t> &_bytes;
    size_t _at = 0;
    bool _failed = false;
};

} // namespace

bool isSave(const std::vector<uint8_t> &bytes) {
    Reader in(bytes);
    const uint32_t count = in.number(4);
    if (count == 0)
        return false;
    for (uint32_t i = 0; i < count && !in.failed(); ++i) {
        in.number(4); // its place in the program's table
        switch (in.number(2) & kTypeMask) {
        case kString:
            in.text();
            break;
        case kFloat:
        case kInteger:
            in.number(4);
            break;
        default:
            return false;
        }
        in.text(); // its name, then the script that has it
        in.text();
    }
    return in.finished();
}

std::vector<SavedMission> savedMissions(const std::filesystem::path &saveDir) {
    std::vector<SavedMission> saves;
    if (saveDir.empty())
        return saves;
    const auto folder = fs::findDirectory(saveDir, "savegame");
    const auto list = folder ? fs::findFile(*folder, "savegame.sav") : std::nullopt;
    std::vector<uint8_t> bytes;
    if (!list || !readFile(*list, bytes))
        return saves;
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t colon = line.find(':');
        SavedMission save;
        if (colon == std::string::npos)
            continue;
        const auto number = std::from_chars(line.data(), line.data() + colon, save.slot);
        if (number.ec != std::errc{} || number.ptr != line.data() + colon || save.slot < 0 || save.slot > kLastSlot)
            continue;
        save.name = line.substr(colon + 1);
        if (save.name == kEmptyName)
            continue;
        char name[16];
        std::snprintf(name, sizeof name, "saveg%02d.sav", save.slot);
        const auto file = fs::findFile(*folder, name);
        std::vector<uint8_t> contents;
        if (!file || !readFile(*file, contents) || !isSave(contents))
            continue;
        save.file = *file;
        saves.push_back(std::move(save));
    }
    return saves;
}

} // namespace reluva::stacademy
