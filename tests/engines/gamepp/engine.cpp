// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game++ as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/gamepp/data/engine-record.txt.
//
//   reluva-tests gamepp.engine [--update]
//
// What's recorded is that it finds a game, the menu of one with a script
// of its own played with the mouse until it starts a mission, and the data
// viewer, a page after another.

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "common/md5.h"
#include "engines/registry.h"
#include "engines/viewer.h"
#include "engines/viewer_registry.h"

#include "tests/engines/gamepp/install.h"
#include "tests/engines/gamepp/made_up_data.h"
#include "tests/engines/gamepp/scripts.h"
#include "tests/support/lucasarts_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

// Types keys into the viewer, one a frame of an animation, and keeps what's shown.
class KeysSystem : public HeadlessSystem {
public:
    explicit KeysSystem(std::vector<uint32_t> keys) : _keys(std::move(keys)) {}

    /** The window's title and what's on the screen before each key. */
    std::vector<std::pair<std::string, std::string>> seen;
    int64_t loudest = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        Md5 md5;
        md5.update(s.pixels.data(), s.pixels.size());
        _shown = md5.hexDigest();
    }
    bool pollEvent(Event &ev) override {
        if (_next >= _keys.size() || getMillis() < (_next + 1) * 35)
            return false;
        seen.emplace_back(title(), _shown);
        ev = Event();
        ev.type = EventType::kKeyDown;
        ev.key = _keys[_next++];
        return true;
    }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        std::vector<int16_t> out(size_t(ms) * size_t(audioRate()) / 1000 * 2);
        if (_audio)
            _audio(out.data(), int(out.size() / 2));
        for (const int16_t v : out)
            loudest = std::max<int64_t>(loudest, std::abs(int(v)));
    }
    Error startAudio(AudioCallback callback) override {
        _audio = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _audio = nullptr; }

private:
    std::vector<uint32_t> _keys;
    size_t _next = 0;
    std::string _shown;
    AudioCallback _audio;
};

std::string text(const test::Bytes &data) {
    return {data.begin(), data.end()};
}

// A second of bars that move, a colour more each frame, and its hum.
test::Bytes makeMovie() {
    std::vector<test::Bytes> frames;
    for (int i = 0; i < 15; ++i) {
        test::MadeUpPicture p;
        p.width = p.height = 64;
        p.sequence = i;
        p.codec = 2;
        p.swap = 1;
        for (int block = 0; block < 64; ++block)
            if (block % 8 == 0 || i == 0)
                p.data.insert(p.data.end(), {0xfe, uint8_t(i * 16), uint8_t(block * 4)});
            else
                p.data.insert(p.data.end(), {0xf5, 0xf8, 0xff}); // from 8 to its left
        test::BigEndianWriter sound;
        std::vector<int16_t> samples(2 * 1470);
        for (size_t s = 0; s < samples.size(); ++s)
            samples[s] = s / 2 % 100 < 50 ? 4000 : -4000;
        sound.u32(1470).add(test::makeVima(samples, 2));
        test::BigEndianWriter frame;
        frame.add(test::chunk("Wave", sound.data)).add(test::chunk("Bl16", p.bytes()));
        frames.push_back(frame.data);
    }
    return test::makeGzip(test::makeSanm(64, 64, frames));
}

// A tenth of a second of music that goes round.
test::Bytes makeMusic() {
    std::vector<int16_t> samples(2 * 2205);
    for (size_t s = 0; s < samples.size(); ++s)
        samples[s] = s / 2 % 40 < 20 ? 9000 : -9000;
    return test::makeImuse(samples, 2, {{2000, 500, 0, 5}});
}

// A file of every kind the viewer shows, in place of the install's archives and beside them.
void makeContents(const std::filesystem::path &dir) {
    const std::string models = "Subsystems/RE3D/Models/";
    const std::vector<uint8_t> main = test::makeRpk({
        {models + "77_Trooper.rto", text(test::makeModel({7, false, 1, 1}))},
        {models + "78_Captain.rto", text(test::makeModel({7, true}))},
        {models + "79_Broken.rto", "not a model"},
        {"Subsystems/RE3D/Animations/78_Walk.rta", text(test::makeAnimation())},
        {"Subsystems/RE3D/Textures/skin.bmp", text(test::makePicture())},
        {"Subsystems/RE3D/Textures/_0_plain.bmp", text(test::makePicture())},
        {"Terrain/M01/land.hmp", text(test::makeHeightMap())},
        {"Terrain/M01/land.gmp", text(test::makeGradeMap())},
        {"Terrain/M01/land.vmp", text(test::makeVisibleMap())},
        {"Terrain/M01/ways.foc", text(test::makePassabilityMap())},
        {"Fonts/plain.fnt", text(test::makeFont())},
        {"Texts/hello.gtx", text(test::makeText())},
        {"Sounds/tone.wav", text(test::makeSound())},
        {"Sides/enumset.pro", "Empire\r\n1\r\nRebels\r\n2\r\n"},
        {"Sides/info.pro", "enumID 1 1\r\n6\r\n"},
        {"Units/code.bin", text(test::makeScript(test::madeUpLines()))},
    });
    const std::vector<uint8_t> speech = test::makeRpk({{"Voice Lines/a.wav", text(test::makeSound())}});
    test::writeMadeUp(dir, {{gamepp::kMainArchive, text(main)},
                            {gamepp::kSpeechArchive, text(speech)},
                            {"Resource/Movies/bars.znm", text(makeMovie())},
                            {"Resource/Movies/broken.znm", "not a movie"},
                            {"Resource/Music/round.imu", text(makeMusic())}});
}

void viewerTest(const GameTarget &target, test::Record &rec) {
    const MetaViewer *viewer = findViewer("gamepp");
    if (!viewer)
        return test::fail("gamepp's viewer isn't registered");
    KeysSystem system({key::kRight, key::kTab, // the archives
                       'v',         'b',         ' ',       key::kRight,  'v',       key::kRight, '/',
                       't',         'r',         'o',       key::kReturn, key::kTab, // models
                       'm',         'm',         'm',       'a',          key::kTab, // the landscape
                       key::kTab,   key::kTab,   key::kTab,                          // textures, fonts, texts
                       ' ',         key::kRight, key::kTab,                          // sounds
                       '.',         ' ',         'a',       'a',          ' ',       key::kRight, key::kTab, // movies
                       key::kRight, ' ',         'a',       'a',          'a',       'k',         'e',
                       key::kTab,                                           // music
                       'n',         key::kDown,  key::kTab, key::kEscape}); // the script
    CHECK(!viewer->create(system, target)->run());
    for (size_t i = 0; i < system.seen.size(); ++i)
        rec.add("viewer." + std::string(i < 10 ? "0" : "") + std::to_string(i),
                system.seen[i].second.substr(0, 16) + " " + system.seen[i].first);
    rec.add("viewer.loudest", system.loudest);
}

// Clicks now and then, and keeps what was on the screen before.
class ClickingSystem : public HeadlessSystem {
public:
    std::vector<std::string> seen;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        Md5 md5;
        md5.update(s.pixels.data(), s.pixels.size());
        _shown = md5.hexDigest();
    }
    bool pollEvent(Event &ev) override {
        if (getMillis() < (_next / 2 + 1) * 1000)
            return false;
        ev = Event();
        ev.type = _next % 2 ? EventType::kMouseUp : EventType::kMouseDown;
        ev.button = MouseButton::kLeft;
        ev.mouseX = 320;
        ev.mouseY = 240;
        if (_next++ % 2 == 0)
            seen.push_back(_shown);
        return true;
    }

private:
    uint64_t _next = 0;
    std::string _shown;
};

// The game's first object: a square and a word, another colour after a
// click, and a mission after the next.
std::string makeMenu() {
    using namespace gamepp;
    using namespace reluva::test;
    constexpr uint32_t kFlat = 0x221;
    constexpr uint32_t kInstance = 0x21f;
    constexpr uint32_t kFont = 0x1a5;
    constexpr uint32_t kStages = 0x3ac;
    const auto command = [](uint32_t library, uint32_t which, std::initializer_list<Words> parts) {
        return MadeUpLine{library, join({{which}, join(parts)})};
    };
    const auto boolean = [](bool b) { return Words{kBool << 16 | kValue, b, 0xffffffff}; };
    const auto colour = [](uint32_t c) { return Words{kColor << 16 | kValue, c, 0xffffffff}; };
    const Words square = variable(0);
    const Words shown = variable(1);
    const Words group = variable(2);
    const Words clicks = variable(3);
    const Words place = structure(4);
    const Words word = structure(5);
    const auto letter = [](char c) { return Words{kChar << 16 | kValue, uint32_t(c), 0xffffffff}; };
    const Words angle{kAngle << 16 | kValue, 0, 0xffffffff};
    MadeUpScript s;
    s.names = {{"Square", kVariable, kFlat}, {"Shown", kVariable, kInstance},
               {"Group", kVariable, kInt},   {"Clicks", kVariable, kInt},
               {"Place", kStructure, kRect}, {"Word", kStructure, kString},
               {"Font", kResource, kFont},   {"Main", kRun, 0, 8},
               {"Begin", kState, 0, 7},      {"Text", kVariable, kInt}};
    s.variables = {
        {"Square", kFlat, 0}, {"Shown", kInstance, 0}, {"Group", kInt, 0}, {"Clicks", kInt, 0}, {"Text", kInt, 0}};
    s.structures = {{"Place", kRect}, {"Word", kString}};
    s.resources = {{"Font", kFont, "plain.fnt"}};
    const auto side = [&](uint32_t member, int32_t n) { return setInt(structure(4, member), 0x5, number(n)); };
    s.threads = {
        {"Main",
         {{"Begin",
           {side(5, -400),
            side(6, -300),
            side(0xa, 400),
            side(0xb, 300),
            command(kStages, 0x50024, {number(0), boolean(true), number(1600.0f)}),
            command(kStages, 0x5000a, {number(0), boolean(true)}),
            command(kFlat, 0x50000, {square, number(10.0f)}),
            command(kFlat, 0xf0000, {square, group, boolean(true)}),
            command(kFlat, 0xf003c, {square, group, place, colour(0xff20407f), angle}),
            {kSet, join({word,
                         operation(kString, 0x114),
                         {1},
                         letter('A'),
                         {1},
                         letter('B'),
                         {0},
                         number(0),
                         operation(kString, 0xa)})},
            command(kFlat, 0xf0028, {square, variable(9), boolean(true), number(0), part(kResource, 6)}),
            command(kFlat, 0xf006e,
                    {square, variable(9), word, structure(4, 1), number(8.0f), number(8.0f), colour(0xff7f7f7f)}),
            command(kInstance, 0x14, {shown, boolean(true), number(0), square})}}}}};
    s.events = {{kEventMouse,
                 {"Clicked",
                  {{kIf, join({{4, 4}, part(kEventFunction, 40), operation(kInt, 0xdc), number(1)})},
                   setInt(clicks, 0x32, number(1)),
                   command(kFlat, 0xf003c, {square, group, place, colour(0xff7f4020), angle}),
                   {kEndIf, {0, 0}},
                   {kIf, join({{6, 6}, clicks, operation(kInt, 0xe6), number(1)})},
                   command(kObjectID, 0x32, {}),
                   {kEndIf, {0, 0}}}}}};
    return text(makeScript(s));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("gamepp");
    if (!engine)
        return test::fail("gamepp isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeForceCommander(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    if (found.empty())
        return test::fail("the made-up install isn't recognised");

    GameTarget target;
    target.engineId = "gamepp";
    target.gameId = found[0].gameId;
    target.description = found[0].description;
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem still;
    const Error none = engine->create(still, target)->run();
    CHECK(none.message.find("The game has no ") != std::string::npos);
    const std::string first = "Force Commander/Game/GameLoader/";
    const std::vector<uint8_t> menu =
        test::makeRpk({{first + "info.pro", test::property("id", "1 2 3") + test::property("bootThread", "7")},
                       {first + "code.bin", makeMenu()},
                       {"Fonts/plain.fnt", text(test::makeFont())},
                       {"Subsystems/RE3D/Textures/_0_plain.bmp", text(test::makePicture())}});
    test::writeMadeUp(dir, {{gamepp::kMainArchive, text(menu)}});
    ClickingSystem system;
    const Error e = engine->create(system, target)->run();
    CHECK(e.message.find("Missions can't be played yet") != std::string::npos);
    CHECK(system.seen.size() == 2 && system.seen[0] != system.seen[1]);
    rec.add("play.frames", system.frames());
    for (const std::string &shown : system.seen)
        rec.add("play.shown." + std::to_string(&shown - system.seen.data()), shown.substr(0, 16));
    makeContents(dir);
    viewerTest(target, rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/gamepp/data/engine-record.txt", "gamepp.engine",
              "tests/engines/gamepp/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
