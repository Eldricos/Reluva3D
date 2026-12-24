// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/game/saves.h"

#include "common/fs.h"
#include "common/stream.h"

#include <bit>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <utility>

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
    std::string text() {
        const uint32_t size = number(4);
        if (_failed || size == 0 || _bytes.size() - _at < size || _bytes[_at + size - 1] != 0) {
            _failed = true;
            return {};
        }
        const auto start = _bytes.begin() + std::ptrdiff_t(_at);
        _at += size;
        return {start, start + std::ptrdiff_t(size - 1)};
    }
    bool failed() const { return _failed; }
    bool finished() const { return !_failed && _at == _bytes.size(); }

private:
    const std::vector<uint8_t> &_bytes;
    size_t _at = 0;
    bool _failed = false;
};

void putNumber(std::vector<uint8_t> &out, uint32_t value, size_t size) {
    for (size_t i = 0; i < size; ++i)
        out.push_back(uint8_t(value >> (8 * i)));
}

void putText(std::vector<uint8_t> &out, const std::string &text) {
    putNumber(out, uint32_t(text.size() + 1), 4);
    out.insert(out.end(), text.begin(), text.end());
    out.push_back(0);
}

} // namespace

SavedVariable::Kind SavedVariable::kind() const {
    switch (type & kTypeMask) {
    case kString:
        return Kind::kText;
    case kFloat:
        return Kind::kFloat;
    default:
        return Kind::kInteger;
    }
}

std::string SavedVariable::value() const {
    if (kind() == Kind::kText)
        return text;
    char written[32];
    if (kind() == Kind::kFloat)
        std::snprintf(written, sizeof written, "%g", double(std::bit_cast<float>(bits)));
    else
        std::snprintf(written, sizeof written, "%d", int32_t(bits));
    return written;
}

bool SavedVariable::setValue(const std::string &written) {
    if (kind() == Kind::kText) {
        text = written;
        return true;
    }
    if (kind() == Kind::kFloat) {
        char *end = nullptr;
        const float value = std::strtof(written.c_str(), &end);
        if (written.empty() || *end != '\0')
            return false;
        bits = std::bit_cast<uint32_t>(value);
        return true;
    }
    int32_t value = 0;
    const auto read = std::from_chars(written.data(), written.data() + written.size(), value);
    if (read.ec != std::errc{} || read.ptr != written.data() + written.size())
        return false;
    bits = uint32_t(value);
    return true;
}

bool readSave(const std::vector<uint8_t> &bytes, std::vector<SavedVariable> &variables) {
    variables.clear();
    Reader in(bytes);
    const uint32_t count = in.number(4);
    if (count == 0)
        return false;
    for (uint32_t i = 0; i < count && !in.failed(); ++i) {
        SavedVariable variable;
        variable.place = in.number(4);
        variable.type = uint16_t(in.number(2));
        switch (variable.type & kTypeMask) {
        case kString:
            variable.text = in.text();
            break;
        case kFloat:
        case kInteger:
            variable.bits = in.number(4);
            break;
        default:
            return false;
        }
        variable.name = in.text();
        variable.script = in.text();
        variables.push_back(std::move(variable));
    }
    return in.finished();
}

std::vector<uint8_t> writeSave(const std::vector<SavedVariable> &variables) {
    std::vector<uint8_t> out;
    putNumber(out, uint32_t(variables.size()), 4);
    for (const SavedVariable &variable : variables) {
        putNumber(out, variable.place, 4);
        putNumber(out, variable.type, 2);
        if (variable.kind() == SavedVariable::Kind::kText)
            putText(out, variable.text);
        else
            putNumber(out, variable.bits, 4);
        putText(out, variable.name);
        putText(out, variable.script);
    }
    return out;
}

bool isSave(const std::vector<uint8_t> &bytes) {
    std::vector<SavedVariable> variables;
    return readSave(bytes, variables);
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
