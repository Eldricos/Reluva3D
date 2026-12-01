// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The characters' looks in LEGO1.DLL: docs/engines/legoisland/formats/characters.md.

#include "engines/legoisland/formats/characters.h"

#include "common/fs.h"
#include "common/pe.h"

#include <algorithm>
#include <cstring>
#include <optional>

namespace reluva::legoisland {

namespace {

// A character's entry: its name, five words the game fills in as it runs,
// then a record a piece, each two choices: (allowed values, list, which).
constexpr uint32_t kEntrySize = 0x108;
constexpr uint32_t kPiecesAt = 0x18;
constexpr uint32_t kRecordSize = 0x18;
// A piece's entry: its name, the part whose LODs it takes, flags, a
// bounding sphere and box, then where it starts: position, direction, up.
constexpr uint32_t kPieceSize = 0x58;
constexpr uint32_t kPieceStartAt = 0x34;
// A colour's entry: its name, then red, green, blue and alpha, each a word.
constexpr uint32_t kColorSize = 0x14;
constexpr size_t kMostEntries = 256;

// The program's memory as its file holds it, by address.
class Image {
public:
    Image(const std::vector<uint8_t> &file, const PeImage &pe) : _file(file), _pe(pe) {}

    std::optional<uint32_t> word(uint32_t address) const {
        const int64_t at = offset(address, 4);
        if (at < 0)
            return std::nullopt;
        uint32_t v = 0;
        std::memcpy(&v, &_file[size_t(at)], 4);
        return v;
    }
    std::optional<uint8_t> byte(uint32_t address) const {
        const int64_t at = offset(address, 1);
        return at < 0 ? std::nullopt : std::optional<uint8_t>(_file[size_t(at)]);
    }
    // A short name in printable characters there, or nothing.
    std::optional<std::string> name(uint32_t address) const {
        const int64_t at = offset(address, 1);
        if (at < 0 || !address)
            return std::nullopt;
        std::string s;
        for (size_t i = size_t(at); i < _file.size() && s.size() < 64; i++) {
            const char c = char(_file[i]);
            if (c == 0)
                return s.empty() ? std::nullopt : std::optional<std::string>(s);
            if (c < 0x20 || c > 0x7e)
                return std::nullopt;
            s += c;
        }
        return std::nullopt;
    }
    // Every address of a word in the file's data equal to `value`.
    std::vector<uint32_t> wordsEqual(uint32_t value) const {
        std::vector<uint32_t> out;
        for (const PeImage::Section &s : _pe.sections)
            for (uint32_t i = 0; i + 4 <= s.rawSize && s.rawOffset + i + 4 <= _file.size(); i += 4) {
                uint32_t v = 0;
                std::memcpy(&v, &_file[s.rawOffset + i], 4);
                if (v == value)
                    out.push_back(uint32_t(_pe.imageBase) + s.virtualAddress + i);
            }
        return out;
    }
    // The address of a string, NUL before and after, in the file.
    std::optional<uint32_t> stringAt(const std::string &text) const {
        const std::string needle = std::string(1, '\0') + text + std::string(1, '\0');
        const auto it = std::search(_file.begin(), _file.end(), needle.begin(), needle.end());
        if (it == _file.end())
            return std::nullopt;
        const uint32_t at = uint32_t(it - _file.begin()) + 1;
        for (const PeImage::Section &s : _pe.sections)
            if (at >= s.rawOffset && at < s.rawOffset + s.rawSize)
                return uint32_t(_pe.imageBase) + s.virtualAddress + (at - s.rawOffset);
        return std::nullopt;
    }

private:
    int64_t offset(uint32_t address, uint32_t size) const {
        if (address < _pe.imageBase)
            return -1;
        const int64_t at = _pe.fileOffset(uint32_t(address - _pe.imageBase));
        return at >= 0 && size_t(at) + size <= _file.size() ? at : -1;
    }
    const std::vector<uint8_t> &_file;
    const PeImage &_pe;
};

// One choice of a piece's record: the list's entry its allowed values pick.
std::optional<std::string> choice(const Image &img, uint32_t record) {
    const auto allowed = img.word(record);
    const auto list = img.word(record + 4);
    const auto which = img.word(record + 8);
    if (!allowed || !list || !which)
        return std::nullopt;
    if (*allowed == 0)
        return std::string();
    const auto value = img.byte(*allowed + *which);
    if (!value)
        return std::nullopt;
    const auto entry = img.word(*list + 4 * *value);
    if (!entry)
        return std::nullopt;
    return img.name(*entry);
}

// A character's entry at `at`, if it reads as one.
std::optional<CharacterLook> readEntry(const Image &img, uint32_t at) {
    const auto nameAt = img.word(at);
    if (!nameAt)
        return std::nullopt;
    const auto name = img.name(*nameAt);
    if (!name)
        return std::nullopt;
    CharacterLook look;
    look.name = fs::toLower(*name);
    for (uint32_t w = 1; w < kPiecesAt / 4; w++)
        if (img.word(at + 4 * w) != 0u)
            return std::nullopt;
    for (size_t p = 0; p < kCharacterPieces.size(); p++) {
        const uint32_t record = at + kPiecesAt + uint32_t(p) * kRecordSize;
        const auto a = choice(img, record);
        const auto b = choice(img, record + 12);
        if (!a || !b)
            return std::nullopt;
        CharacterPieceLook &piece = look.pieces[p];
        piece.part = fs::toLower(*a);
        const std::string second = fs::toLower(*b);
        (second.ends_with(".gif") ? piece.texture : piece.color) = second;
    }
    return look;
}

} // namespace

const CharacterLook *CharacterLooks::find(const std::string &name) const {
    const std::string n = fs::toLower(name);
    for (const CharacterLook &c : characters)
        if (c.name == n)
            return &c;
    return nullptr;
}

const LegoColor *CharacterLooks::color(const std::string &name) const {
    const std::string n = fs::toLower(name);
    for (const LegoColor &c : colors)
        if (c.name == n)
            return &c;
    return nullptr;
}

const LegoColor *CharacterLooks::colorByName(const std::string &material) const {
    std::string n = fs::toLower(material);
    if (n.starts_with("indir-f-") || n.starts_with("indir-g-")) {
        const auto it = paints.find("c_" + n.substr(8));
        if (it == paints.end())
            return nullptr;
        n = it->second;
    }
    return color(n);
}

Error readCharacterLooks(const std::vector<uint8_t> &dll, CharacterLooks &out) {
    out = CharacterLooks();
    PeImage pe;
    if (Error e = parsePe(dll, pe))
        return e;
    const Image img(dll, pe);

    const auto pepper = img.stringAt("pepper");
    if (!pepper)
        return Error::fail("LEGO1.DLL holds no characters' table (no \"pepper\")");
    for (const uint32_t start : img.wordsEqual(*pepper)) {
        std::vector<CharacterLook> found;
        for (uint32_t at = start; found.size() < kMostEntries; at += kEntrySize) {
            auto look = readEntry(img, at);
            if (!look)
                break;
            found.push_back(std::move(*look));
        }
        if (found.size() > out.characters.size())
            out.characters = std::move(found);
    }
    if (out.characters.empty())
        return Error::fail("LEGO1.DLL's characters' table wasn't found");

    const auto black = img.stringAt("lego black");
    if (!black)
        return Error::fail("LEGO1.DLL holds no colours' table (no \"lego black\")");
    for (const uint32_t start : img.wordsEqual(*black)) {
        std::vector<LegoColor> found;
        for (uint32_t at = start; found.size() < kMostEntries; at += kColorSize) {
            const auto nameAt = img.word(at);
            const auto name = nameAt ? img.name(*nameAt) : std::nullopt;
            if (!name || !fs::toLower(*name).starts_with("lego"))
                break;
            LegoColor c;
            c.name = fs::toLower(*name);
            bool fits = true;
            for (uint32_t k = 0; k < 3; k++) {
                const auto v = img.word(at + 4 + 4 * k);
                fits = fits && v && *v <= 255;
                c.rgb[k] = fits ? uint8_t(*v) : 0;
            }
            if (!fits)
                break;
            found.push_back(c);
        }
        if (found.size() > out.colors.size())
            out.colors = std::move(found);
    }
    if (out.colors.empty())
        return Error::fail("LEGO1.DLL's colours' table wasn't found");

    // The pieces' table: each entry names its piece, in kCharacterPieces' order.
    if (const auto body = img.stringAt("body"))
        for (const uint32_t start : img.wordsEqual(*body)) {
            if (img.word(start + 4) != *body)
                continue;
            bool fits = true;
            for (size_t p = 0; p < kCharacterPieces.size() && fits; p++) {
                const uint32_t at = start + uint32_t(p) * kPieceSize;
                const auto nameAt = img.word(at);
                const auto name = nameAt ? img.name(*nameAt) : std::nullopt;
                fits = name && fs::toLower(*name) == kCharacterPieces[p];
                CharacterPieceStart &st = out.starts[p];
                for (uint32_t k = 0; k < 9 && fits; k++) {
                    const auto w = img.word(at + kPieceStartAt + 4 * k);
                    fits = w.has_value();
                    float v = 0;
                    if (fits)
                        std::memcpy(&v, &*w, 4);
                    (k < 3 ? st.position : k < 6 ? st.direction : st.up)[k % 3] = v;
                }
            }
            if (fits) {
                out.hasStarts = true;
                break;
            }
        }

    // The paints' defaults (LEGO1 0x100f3e58): pairs of a "c_" variable's
    // name and a colour's, the longest run of them in the data.
    for (const PeImage::Section &sec : pe.sections) {
        const uint32_t base = uint32_t(pe.imageBase) + sec.virtualAddress;
        for (uint32_t at = base; at + 8 <= base + sec.rawSize; at += 4) {
            std::map<std::string, std::string> run;
            uint32_t a = at;
            for (; run.size() < kMostEntries; a += 8) {
                const auto k = img.word(a);
                const auto v = img.word(a + 4);
                const auto key = k ? img.name(*k) : std::nullopt;
                const auto value = v ? img.name(*v) : std::nullopt;
                if (!key || !value || !fs::toLower(*key).starts_with("c_") || !fs::toLower(*value).starts_with("lego"))
                    break;
                run[fs::toLower(*key)] = fs::toLower(*value);
            }
            if (run.size() > out.paints.size())
                out.paints = std::move(run);
            if (a > at)
                at = a - 4;
        }
    }
    return Error::success();
}

} // namespace reluva::legoisland
