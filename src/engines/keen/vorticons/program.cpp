// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/program.h"

#include "common/bytes.h"
#include "common/lzexe.h"
#include "engines/keen/dos_screen.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons {

namespace {

// Where everything is in a release's unpacked program; 0 for what it hasn't got.
struct Places {
    size_t programSize;
    size_t tiles;
    size_t tileCount;
    size_t exitScreen;
    size_t sounds;
    size_t help;
    size_t story;
    size_t ending;
    size_t previews;
    size_t data;
};

// In episode 1's data.
constexpr size_t kRandomNumbers = 0x5159;
constexpr size_t kRandomAddends = 0x5281;

constexpr std::array<Places, 3> kPlaces = {{
    {0x18684, 0x130f8, 611, 0x12080, 0, 0, 0, 0, 0, 0x13050},
    {0x1cd90, 0x17828, 689, 0x11780, 0x12730, 0x15bc0, 0x16ac0, 0x15840, 0x163a0, 0},
    {0x1f080, 0x198c8, 715, 0x12ac0, 0x13a70, 0x179d0, 0x18bd0, 0x181a0, 0x184e0, 0},
}};

} // namespace

Error Program::load(std::span<const uint8_t> file, int episode) {
    *this = {};
    DosProgram program;
    if (Error err = unpackLzexe(file, program))
        return err;
    if (episode < 1 || episode > int(kPlaces.size()))
        return Error::fail("there's no such episode");
    const Places &places = kPlaces[size_t(episode - 1)];
    if (program.image.size() != places.programSize)
        return Error::fail("it isn't from a release Reluva knows");
    _image = std::move(program.image);
    _episode = episode;
    const std::span<const uint8_t> image = _image;
    // Six lists of a word for each tile.
    const auto word = [&](size_t list, size_t tile) {
        return int16_t(readLE16(&image[places.tiles + (list * places.tileCount + tile) * 2]));
    };
    for (size_t i = 0; i < places.tileCount; ++i)
        _tiles.push_back({word(0, i), word(1, i), word(2, i), word(3, i), word(4, i), word(5, i)});
    _exitScreen = readDosScreen(image.subspan(places.exitScreen));
    if (places.sounds)
        _sounds = image.subspan(places.sounds);
    if (places.data) {
        _data = image.subspan(places.data);
        std::copy_n(&_data[kRandomNumbers], _randomTables.numbers.size(), _randomTables.numbers.begin());
        for (size_t i = 0; i < _randomTables.addends.size(); ++i)
            _randomTables.addends[i] = readLE16(&_data[kRandomAddends + i * 2]);
    }
    return Error::success();
}

std::string Program::strings(uint16_t address, int count) const {
    std::string out;
    size_t at = address;
    for (int i = 0; i < count; ++i) {
        while (at < _data.size() && _data[at] != 0)
            out += char(_data[at++]);
        ++at;
    }
    return out;
}

std::vector<uint16_t> Program::words(uint16_t address, size_t count) const {
    std::vector<uint16_t> out(count);
    for (size_t i = 0; i < count; ++i)
        if (const size_t at = address + i * 2; at + 2 <= _data.size())
            out[i] = readLE16(&_data[at]);
    return out;
}

std::span<const uint8_t> Program::text(const std::string &name) const {
    if (_episode == 0)
        return {};
    const Places &places = kPlaces[size_t(_episode - 1)];
    const size_t at = name == "HELPTEXT"   ? places.help
                      : name == "STORYTXT" ? places.story
                      : name == "ENDTEXT"  ? places.ending
                      : name == "PREVIEWS" ? places.previews
                                           : 0;
    return at ? std::span<const uint8_t>(_image).subspan(at) : std::span<const uint8_t>();
}

} // namespace reluva::keen::vorticons
