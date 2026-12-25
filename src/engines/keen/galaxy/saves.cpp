// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/saves.h"

#include "common/bytes.h"
#include "engines/keen/files.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/world.h"
#include "engines/keen/rlew.h"

#include <algorithm>
#include <span>
#include <string_view>

namespace reluva::keen::galaxy {

namespace {

// Every file starts with it, with the episode's number.
constexpr size_t kMarkSize = 3;
std::string markOf(int episode) {
    return "CK" + std::to_string(episode);
}

// A saved game's start: the mark, a number that says it's one, whether the
// slot was used before, and the name.
constexpr size_t kStartSize = 42;
constexpr size_t kSign = 4;
constexpr uint16_t kIsGame = 0xa537;
constexpr size_t kUsed = 6;
constexpr size_t kName = 8;

constexpr uint16_t kRun = 0xabcd;
constexpr size_t kObjectSize = 76;

// Goes over numbers as the program has them one after another, to read them or to write them.
class Reader {
public:
    explicit Reader(std::span<const uint8_t> bytes) : _bytes(bytes) {}
    template<typename Number>
    void word(Number &value) {
        value = Number(int16_t(readLE16(take(2))));
    }
    void doubleWord(int32_t &value) { value = int32_t(readLE32(take(4))); }

private:
    const uint8_t *take(size_t size) {
        const uint8_t *at = _bytes.data();
        _bytes = _bytes.subspan(size);
        return at;
    }
    std::span<const uint8_t> _bytes;
};

class Writer {
public:
    explicit Writer(std::vector<uint8_t> &bytes) : _bytes(bytes) {}
    template<typename Number>
    void word(const Number &value) {
        const auto number = uint16_t(value);
        _bytes.push_back(uint8_t(number));
        _bytes.push_back(uint8_t(number >> 8));
    }
    void doubleWord(const int32_t &value) {
        word(uint32_t(value) & 0xffff);
        word(uint32_t(value) >> 16);
    }

private:
    std::vector<uint8_t> &_bytes;
};

// Of the progress, in episode 4; episode 5's has the number of fuses besides.
constexpr size_t kProgressSize = 86;
constexpr int kWithFuses = 5;

size_t progressSize(int episode) {
    return kProgressSize + (episode == kWithFuses ? 2 : 0);
}

template<typename Pass, typename Of>
void passProgress(Pass &pass, Of &progress, int episode) {
    pass.word(progress.mapX);
    pass.word(progress.mapY);
    for (auto &done : progress.done)
        pass.word(done);
    pass.doubleWord(progress.score);
    pass.doubleWord(progress.nextLife);
    pass.word(progress.shots);
    pass.word(progress.drops);
    pass.word(progress.gear);
    pass.word(progress.rescued);
    if (episode == kWithFuses)
        pass.word(progress.fuses);
    for (auto &key : progress.keys)
        pass.word(key);
    pass.word(progress.level);
    pass.word(progress.lives);
    pass.word(progress.difficulty);
}

template<typename Pass, typename Of>
void passBox(Pass &pass, Of &box) {
    pass.word(box.left);
    pass.word(box.top);
    pass.word(box.right);
    pass.word(box.bottom);
    pass.word(box.middle);
}

// All but the last three numbers, which are places in the program's memory.
template<typename Pass, typename Of>
void passObject(Pass &pass, Of &o) {
    pass.word(o.kind);
    pass.word(o.activity);
    pass.word(o.changed);
    pass.word(o.clipping);
    pass.word(o.skips);
    pass.word(o.x);
    pass.word(o.y);
    pass.word(o.facingX);
    pass.word(o.facingY);
    pass.word(o.moveX);
    pass.word(o.moveY);
    pass.word(o.speedX);
    pass.word(o.speedY);
    pass.word(o.time);
    pass.word(o.state);
    pass.word(o.picture);
    pass.word(o.layer);
    passBox(pass, o.box);
    passBox(pass, o.tiles);
    pass.word(o.ground);
    pass.word(o.wallLeft);
    pass.word(o.ceiling);
    pass.word(o.wallRight);
    for (auto &own : o.own)
        pass.word(own);
}

int placeOf(const Object *object, const Program &program) {
    return object ? program.objectsPlace() + object->number * int(kObjectSize) : 0;
}

// Whether an object from a file is one that a level can have.
bool isSound(const Object &o, const Data &data) {
    const int first = int(Graphics::kFirstPicture + data.graphics.pictures.size());
    const bool pictured =
        o.picture == 0 || (o.picture >= first && o.picture < first + int(data.graphics.sprites.size()));
    return pictured && data.program.isState(o.state) && o.activity <= Activity::kUntilOutside &&
           o.clipping <= Clipping::kWhole && o.layer <= Layer::kTop;
}

std::string gameFile(int episode, int slot) {
    return "SAVEGAM" + std::to_string(slot) + ".CK" + std::to_string(episode);
}

std::string settingsFile(int episode) {
    return "CONFIG.CK" + std::to_string(episode);
}

} // namespace

std::vector<uint8_t> packGame(const World &world, const std::string &name) {
    const Game &game = world.game;
    const std::string mark = markOf(game.data.episode);
    std::vector<uint8_t> file(kStartSize);
    std::copy_n(mark.begin(), kMarkSize, file.begin());
    writeLE16(&file[kSign], kIsGame);
    writeLE16(&file[kUsed], 1);
    std::copy_n(name.begin(), std::min(name.size(), kLongestSaveName), file.begin() + ptrdiff_t(kName));
    Writer writer(file);
    passProgress(writer, game.progress, game.data.episode);
    writer.word(0);
    for (const Plane plane : {Plane::kBack, Plane::kFront, Plane::kInfo}) {
        const std::vector<uint8_t> packed = packRlew(world.level.plane(plane), kRun);
        writer.word(packed.size());
        file.insert(file.end(), packed.begin(), packed.end());
    }
    for (const Object *o = world.objects.first(); o; o = o->next) {
        passObject(writer, *o);
        writer.word(0);
        writer.word(placeOf(o->next, game.data.program));
        writer.word(placeOf(o->previous, game.data.program));
    }
    return file;
}

bool unpackStart(const std::vector<uint8_t> &file, int episode, SavedGame &out) {
    const std::string mark = markOf(episode);
    if (file.size() < kStartSize + progressSize(episode) || !std::equal(mark.begin(), mark.end(), file.begin()) ||
        readLE16(&file[kSign]) != kIsGame)
        return false;
    const auto name = file.begin() + ptrdiff_t(kName);
    out.name = std::string(name, std::find(name, name + ptrdiff_t(kLongestSaveName), uint8_t(0)));
    Reader reader(std::span<const uint8_t>(file).subspan(kStartSize));
    passProgress(reader, out.progress, episode);
    const Progress &progress = out.progress;
    return progress.level >= 0 && size_t(progress.level) < progress.done.size() &&
           progress.difficulty <= Difficulty::kHard;
}

bool unpackGame(const std::vector<uint8_t> &file, const Data &data, SavedGame &out) {
    if (!unpackStart(file, data.episode, out))
        return false;
    std::span<const uint8_t> left = std::span(file).subspan(kStartSize + progressSize(data.episode));
    const auto map = std::ranges::find(data.maps, out.progress.level, &Map::number);
    if (map == data.maps.end())
        return false;
    for (std::vector<uint16_t> &plane : out.planes) {
        const size_t size = left.size() < 2 ? 0 : readLE16(left.data());
        size_t used = 0;
        if (left.size() < 2 + size || unpackRlew(left.subspan(2, size), kRun, map->back.size(), plane, used))
            return false;
        left = left.subspan(2 + size);
    }
    out.objects.clear();
    for (bool more = true; more;) {
        if (left.size() < kObjectSize || out.objects.size() == size_t(Objects::kMost))
            return false;
        Object &object = out.objects.emplace_back();
        Reader numbers(left);
        passObject(numbers, object);
        constexpr size_t kNext = 72;
        more = readLE16(&left[kNext]) != 0;
        left = left.subspan(kObjectSize);
        if (!isSound(object, data))
            return false;
    }
    return out.objects.size() >= 2;
}

std::optional<std::filesystem::path> findSave(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                              int episode, int slot) {
    return findWritten(saves, dir, gameFile(episode, slot));
}

std::optional<std::string> saveName(const Game &game, int slot) {
    SavedGame saved;
    if (!unpackStart(readWritten(game.saves, game.dir, gameFile(game.data.episode, slot)), game.data.episode, saved))
        return std::nullopt;
    return saved.name;
}

std::optional<SavedGame> loadGame(const Game &game, int slot) {
    SavedGame saved;
    if (!unpackGame(readWritten(game.saves, game.dir, gameFile(game.data.episode, slot)), game.data, saved))
        return std::nullopt;
    return saved;
}

bool saveGame(const Game &game, int slot, const std::string &name) {
    return writeWritten(game.saves, gameFile(game.data.episode, slot), packGame(*game.world, name));
}

// The settings.

namespace {

constexpr uint16_t kVersion = 4;
constexpr size_t kFixedStart = 6;
constexpr size_t kSettingsSize = 557;

} // namespace

void loadSettings(Game &game) {
    const std::vector<uint8_t> file = readWritten(game.saves, game.dir, settingsFile(game.data.episode));
    const std::string mark = markOf(game.data.episode);
    if (file.size() != kSettingsSize || !std::equal(mark.begin(), mark.end(), file.begin()) ||
        readLE16(&file[4]) != kVersion) {
        game.scores = Scores::load(game.data.program.data(game.episode.words.firstScores, Scores::kSize));
        return;
    }
    game.scores = Scores::load(std::span(file).subspan(kFixedStart, Scores::kSize));
    size_t at = kFixedStart + Scores::kSize;
    const auto word = [&] {
        at += 2;
        return readLE16(&file[at - 2]);
    };
    const int sound = word();
    const bool music = word() != 0;
    word(); // which joystick, if any
    KeyChoice keys;
    keys.jump = file[at++];
    keys.pogo = file[at++];
    for (uint8_t &key : keys.directions)
        key = file[at++];
    game.options.scoreBox = word() != 0;
    game.options.svga = word() != 0;
    const bool quiet = word() != 0;
    word(); // whether there was an AdLib
    game.options.smooth = word() != 0;
    game.options.twoButtons = word() != 0;
    keys.shoot = file[at];
    if (std::max({keys.jump, keys.pogo, keys.shoot, *std::ranges::max_element(keys.directions)}) < 128)
        game.console.setKeyChoice(keys);
    game.console.setSoundCard(SoundCard(std::min(sound, int(SoundCard::kAdLib))), quiet);
    game.console.setMusicOn(music);
}

void saveSettings(const Game &game) {
    std::vector<uint8_t> file(kFixedStart);
    const std::string mark = markOf(game.data.episode);
    std::copy_n(mark.begin(), kMarkSize, file.begin());
    writeLE16(&file[4], kVersion);
    const auto scores = game.scores.save();
    file.insert(file.end(), scores.begin(), scores.end());
    Writer writer(file);
    const Console &console = game.console;
    writer.word(console.soundCard());
    writer.word(console.musicOn());
    writer.word(0);
    const KeyChoice &keys = console.keyChoice();
    file.push_back(keys.jump);
    file.push_back(keys.pogo);
    file.insert(file.end(), keys.directions.begin(), keys.directions.end());
    writer.word(game.options.scoreBox);
    writer.word(game.options.svga);
    writer.word(console.quiet());
    writer.word(1);
    writer.word(game.options.smooth);
    writer.word(game.options.twoButtons);
    file.push_back(keys.shoot);
    // A gamepad, and its buttons.
    for (int i = 0; i < 5; ++i)
        writer.word(0);
    writeWritten(game.saves, settingsFile(game.data.episode), file);
}

} // namespace reluva::keen::galaxy
