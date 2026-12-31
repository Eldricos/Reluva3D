// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/recording.h"

#include "common/save_replace.h"
#include "common/serializer.h"
#include "common/stream.h"
#include "engines/strata/app/saves.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/game/things.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <utility>

namespace reluva::strata {

namespace {

constexpr char kMagic[8] = {'S', 'T', 'R', 'A', 'T', 'A', 'D', 'M'};
// 3 has a second byte of buttons, for crouching; 2 keeps the pack the player starts with. 1 and 2 still play.
constexpr uint32_t kVersion = 3;
// A tick's bytes: four floats, the buttons, the weapon, the cycle and the cheats, and from version 3 the second
// byte of buttons.
uint32_t tickBytes(uint32_t version) {
    return 4 * 4 + 4 + (version >= 3 ? 1 : 0);
}

namespace button {
constexpr uint8_t kRun = 1 << 0;
constexpr uint8_t kFire = 1 << 1;
constexpr uint8_t kUse = 1 << 2;
constexpr uint8_t kJump = 1 << 3;
constexpr uint8_t kCentre = 1 << 4;
constexpr uint8_t kUseItem = 1 << 5;
constexpr uint8_t kItemNext = 1 << 6;
constexpr uint8_t kItemBack = 1 << 7;
constexpr uint8_t kCrouch = 1 << 0; // of the second byte
constexpr uint8_t kMore = kCrouch;  // every bit of the second byte that means something
} // namespace button

// A float by its bits, so the recording gives the world exactly what it was given.
void syncFloat(Serializer &s, float &v) {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof bits);
    s.syncAsUint32(bits);
    std::memcpy(&v, &bits, sizeof bits);
}

void syncHeader(Serializer &s, RecordingHeader &h) {
    s.syncString(h.project);
    s.syncString(h.map);
    s.syncAsUint32(h.content);
    s.syncAsInt(h.skill, 1);
    s.syncAsUint32(h.seed);
    syncInventory(s, h.inventory);
    if (s.version() >= 2)
        syncPack(s, h.inventory.pack);
    s.syncAsBool(h.autoaim);
    if (s.isLoading() && (h.skill < 0 || h.skill >= kSkills || !validMapName(h.map)))
        s.fail();
}

void syncTick(Serializer &s, RecordedTick &t) {
    TickInput &in = t.input;
    syncFloat(s, in.forward);
    syncFloat(s, in.strafe);
    syncFloat(s, in.turn);
    syncFloat(s, in.look);
    uint8_t buttons = uint8_t((in.run ? button::kRun : 0) | (in.fire ? button::kFire : 0) |
                              (in.use ? button::kUse : 0) | (in.jump ? button::kJump : 0) |
                              (in.centre ? button::kCentre : 0) | (in.useItem ? button::kUseItem : 0) |
                              (in.itemCycle > 0 ? button::kItemNext : 0) | (in.itemCycle < 0 ? button::kItemBack : 0));
    s.syncAsByte(buttons);
    int8_t weapon = int8_t(in.weapon);
    int8_t cycle = int8_t(in.cycle);
    uint8_t w = uint8_t(weapon);
    uint8_t c = uint8_t(cycle);
    s.syncAsByte(w);
    s.syncAsByte(c);
    s.syncAsByte(t.cheats);
    uint8_t more = in.crouch ? button::kCrouch : 0;
    if (s.version() >= 3)
        s.syncAsByte(more);
    if (!s.isLoading())
        return;
    in.crouch = more & button::kCrouch;
    in.run = buttons & button::kRun;
    in.fire = buttons & button::kFire;
    in.use = buttons & button::kUse;
    in.jump = buttons & button::kJump;
    in.centre = buttons & button::kCentre;
    in.useItem = buttons & button::kUseItem;
    in.itemCycle = (buttons & button::kItemNext) ? 1 : (buttons & button::kItemBack) ? -1 : 0;
    in.weapon = int8_t(w);
    in.cycle = int8_t(c);
    const uint8_t both = button::kItemNext | button::kItemBack;
    if ((buttons & both) == both || (more & ~button::kMore) || (t.cheats & ~cheat::kAll) || in.weapon < -1 ||
        in.weapon >= kWeapons || in.cycle < -1 || in.cycle > 1)
        s.fail();
}

// FNV-1a: a check that the bytes are the same, nothing more.
uint32_t fnv(uint32_t hash, const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    for (std::istreambuf_iterator<char> i(in), end; i != end; ++i)
        hash = (hash ^ uint8_t(*i)) * 16777619u;
    return hash;
}

} // namespace

Error writeRecording(const std::filesystem::path &file, const Recording &recording) {
    MemoryWriteStream out;
    out.write(kMagic, sizeof kMagic);
    out.writeUint32LE(kVersion);
    Serializer s(nullptr, &out);
    s.setVersion(kVersion);
    RecordingHeader h = recording.header;
    syncHeader(s, h);
    uint32_t count = uint32_t(recording.ticks.size());
    s.syncAsUint32(count);
    for (RecordedTick t : recording.ticks)
        syncTick(s, t);
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (!replaceSaveFile(file, out.data()))
        return Error::fail("couldn't write " + file.string());
    return Error::success();
}

Error readRecording(const std::filesystem::path &file, Recording &out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("can't open " + file.filename().string());
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (data.size() < sizeof kMagic + 4 || std::memcmp(data.data(), kMagic, sizeof kMagic) != 0)
        return Error::fail(file.filename().string() + " isn't a Strata demo");
    MemoryReadStream stream(std::move(data));
    uint8_t magic[sizeof kMagic];
    stream.read(magic, sizeof magic);
    Serializer s(&stream, nullptr);
    uint32_t version = 0;
    s.syncAsUint32(version);
    if (version < 1 || version > kVersion)
        return Error::fail(file.filename().string() + " was recorded by a version of Strata this one can't play");
    s.setVersion(version);
    Recording r;
    syncHeader(s, r.header);
    uint32_t count = 0;
    s.syncAsUint32(count);
    // As many as the bytes left hold, exactly: one cut short, or with more after, is damaged.
    if (s.err() || uint64_t(count) * tickBytes(version) != uint64_t(stream.size() - stream.pos()))
        return Error::fail(file.filename().string() + " is damaged");
    r.ticks.resize(count);
    for (RecordedTick &t : r.ticks)
        syncTick(s, t);
    if (s.err())
        return Error::fail(file.filename().string() + " is damaged");
    out = std::move(r);
    return Error::success();
}

uint32_t contentChecksum(const Project &project, const std::string &map) {
    uint32_t hash = fnv(2166136261u, project.mapFile(map));
    return fnv(hash, project.dir / kThingsFile);
}

uint32_t recordingSeed(uint32_t seed, int start) {
    // Mixed, so each start's draws differ from the last's; never 0, which the xorshift can't leave.
    uint32_t x = seed + uint32_t(start) * 2654435761u;
    x ^= x >> 16;
    x *= 2246822519u;
    x ^= x >> 13;
    return x ? x : 1;
}

void applyCheats(World &world, uint8_t cheats) {
    if (cheats & cheat::kGod)
        world.god = !world.god;
    if (cheats & cheat::kNoclip)
        world.noclip = !world.noclip;
    if (cheats & cheat::kGiveAll)
        world.giveAll();
    if (cheats & cheat::kKillAll)
        world.killAll();
    if (cheats & cheat::kReveal)
        world.revealMap();
}

RecordingRun::RecordingRun(const Project &project, TextureSet &textures, const ThingCatalog &things,
                           std::unique_ptr<Level> &level, std::unique_ptr<World> &world)
    : _project(project), _textures(textures), _things(things), _level(level), _world(world) {
}

Error RecordingRun::record(const RecordingHeader &header) {
    _recording = {};
    _recording.header = header;
    _recording.header.content = contentChecksum(_project, header.map);
    _playing = false;
    _at = 0;
    _starts = 0;
    return startMap();
}

Error RecordingRun::play(Recording recording) {
    if (recording.header.project != _project.title)
        return Error::fail("that demo was recorded in another project, " + recording.header.project);
    if (recording.header.content != contentChecksum(_project, recording.header.map))
        return Error::fail("the map " + recording.header.map + " has changed since the demo was recorded");
    _recording = std::move(recording);
    _playing = true;
    _at = 0;
    _starts = 0;
    return startMap();
}

Error RecordingRun::startMap() {
    auto level = std::make_unique<Level>();
    if (Error e = loadMap(_project.mapFile(_recording.header.map), _textures, *level))
        return e;
    // The World holds the Level it's given: the old one goes only once the new World doesn't need it.
    auto world = std::make_unique<World>(*level, _things, _textures, _recording.header.skill,
                                         _recording.header.inventory, recordingSeed(_recording.header.seed, _starts));
    world->autoaim = _recording.header.autoaim;
    _world = std::move(world);
    _level = std::move(level);
    ++_starts;
    return Error::success();
}

void RecordingRun::tick(const TickInput &in, uint8_t cheats) {
    _recording.ticks.push_back({in, cheats});
    _world->tick(in);
    afterTick();
}

bool RecordingRun::step() {
    if (_at >= _recording.ticks.size() || _world->exit() != Exit::kNone)
        return false;
    const RecordedTick &t = _recording.ticks[_at];
    applyCheats(*_world, t.cheats);
    _world->tick(t.input);
    afterTick();
    return true;
}

void RecordingRun::afterTick() {
    ++_at;
    if (_world->restartRequested())
        if (startMap())
            _at = _recording.ticks.size(); // the map gone between: nothing more can be played
}

} // namespace reluva::strata
