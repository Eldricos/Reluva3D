// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/formats/saved_game.h"

#include "common/bytes.h"
#include "engines/ikusa/galaxyangel/formats/pak.h"

#include <cstddef>
#include <type_traits>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr uint32_t kMagic = tagLE('G', 'A', 'P', '0');
constexpr uint32_t kPlaceBytes = 0x1c;
constexpr uint32_t kVariableBytes = 0x1cc; // as the program keeps them, its two blocks' bookkeeping included
constexpr uint32_t kClockBytes = 3;
constexpr uint32_t kW024Bytes = 0x5c;

// The file's fields in order, either way: both walk the same list, fields().
class Reader {
public:
    explicit Reader(const std::vector<uint8_t> &data) : _data(data) {}

    template<typename T>
    void value(T &out) {
        std::make_unsigned_t<T> bits = 0;
        for (size_t i = 0; i < sizeof(T); ++i)
            bits = std::make_unsigned_t<T>(bits | std::make_unsigned_t<T>(next()) << 8 * i);
        out = T(bits);
    }
    void expect(uint32_t wanted) {
        uint32_t is = 0;
        value(is);
        _good = _good && is == wanted;
    }
    void block(std::vector<uint8_t> &out) {
        uint32_t size = 0;
        value(size);
        if (size > _data.size() - _at) {
            _good = false;
            return;
        }
        out.assign(_data.begin() + ptrdiff_t(_at), _data.begin() + ptrdiff_t(_at + size));
        _at += size;
    }
    void pilots(std::vector<SavedGame::Pilot> &out) {
        uint32_t count = 0;
        value(count);
        expect(sizeof(SavedGame::Pilot));
        _good = _good && count <= (_data.size() - _at) / sizeof(SavedGame::Pilot);
        out.assign(_good ? count : 0, {});
        for (SavedGame::Pilot &pilot : out)
            for (int32_t &each : pilot)
                value(each);
    }
    bool whole() const { return _good && _at == _data.size(); }

private:
    uint8_t next() {
        _good = _good && _at < _data.size();
        return _good ? _data[_at++] : 0;
    }

    const std::vector<uint8_t> &_data;
    size_t _at = 0;
    bool _good = true;
};

class Writer {
public:
    template<typename T>
    void value(T &in) {
        for (size_t i = 0; i < sizeof(T); ++i)
            data.push_back(uint8_t(std::make_unsigned_t<T>(in) >> 8 * i));
    }
    void expect(uint32_t wanted) { value(wanted); }
    void block(std::vector<uint8_t> &in) {
        expect(uint32_t(in.size()));
        data.insert(data.end(), in.begin(), in.end());
    }
    void pilots(std::vector<SavedGame::Pilot> &in) {
        expect(uint32_t(in.size()));
        expect(sizeof(SavedGame::Pilot));
        for (SavedGame::Pilot &pilot : in)
            for (int32_t &each : pilot)
                value(each);
    }

    std::vector<uint8_t> data;
};

template<typename Walk>
void fields(Walk &walk, SavedGame &game) {
    const auto each = [&walk](auto &list) {
        for (auto &one : list)
            walk.value(one);
    };
    walk.expect(kMagic);
    each(game.savedAt);
    walk.expect(kPlaceBytes);
    walk.value(game.chapter);
    walk.value(game.part);
    walk.value(game.scene);
    each(game.unknownPlace);
    walk.value(game.w100);
    walk.value(game.w099);
    walk.expect(kVariableBytes);
    each(game.flags);
    each(game.bits2);
    each(game.bits4);
    each(game.bits8);
    each(game.w004);
    each(game.w014);
    walk.value(game.unknown198);
    walk.block(game.block19c);
    walk.block(game.block1b0);
    each(game.unknown1c4);
    walk.expect(kClockBytes);
    walk.value(game.day);
    walk.value(game.hour);
    walk.value(game.minute);
    walk.expect(kW024Bytes);
    each(game.w024);
    walk.pilots(game.pilots);
}

} // namespace

Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out) {
    std::vector<uint8_t> data;
    if (Error e = unpack(file, "the saved game", data))
        return e;
    Reader reader(data);
    SavedGame game;
    fields(reader, game);
    if (!reader.whole())
        return Error::fail("it isn't one of the game's saved games");
    out = std::move(game);
    return Error::success();
}

std::vector<uint8_t> writeSavedGame(const SavedGame &game) {
    Writer writer;
    SavedGame copy = game;
    fields(writer, copy);
    return pack(writer.data);
}

} // namespace reluva::ikusa::galaxyangel
