// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a Tile Puzzle game is heard with: the files it may name, its tunes
// and the sounds of its own, made here as the tests need them.

#include "audio/mixer.h"
#include "audio/wav.h"
#include "common/fs.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "engines/registry.h"
#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"
#include "engines/tilepuzzle/game/world.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <fstream>

using namespace reluva;
using namespace reluva::tilepuzzle;
namespace stdfs = std::filesystem;

namespace {

constexpr int kRate = 22050;

void write(const stdfs::path &file, const std::vector<uint8_t> &data) {
    stdfs::create_directories(file.parent_path());
    CHECK(writeFile(file, data));
}

// A sound at one level all along, to tell it by.
std::vector<uint8_t> flatWav(int16_t level, int frames, int channels = 1) {
    audio::Sound sound;
    sound.rate = kRate;
    sound.channels = channels;
    sound.samples.assign(size_t(frames) * size_t(channels), level);
    return audio::encodePcmWav(sound);
}

// One note for a beat, and `more` messages before it.
std::vector<uint8_t> midi(std::vector<uint8_t> more = {}) {
    std::vector<uint8_t> track = std::move(more);
    for (int byte : {0, 0x90, 60, 100, 96, 0x80, 60, 0, 0, 0xff, 0x2f, 0})
        track.push_back(uint8_t(byte));
    std::vector<uint8_t> out = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0};
    out.push_back(uint8_t(track.size()));
    out.insert(out.end(), track.begin(), track.end());
    return out;
}

// The left side of what's heard in the next `frames`.
std::vector<int16_t> heard(audio::Mixer &mixer, int frames) {
    std::vector<int16_t> both(size_t(frames) * 2);
    mixer.mix(both.data(), frames);
    std::vector<int16_t> left;
    for (size_t i = 0; i < both.size(); i += 2)
        left.push_back(both[i]);
    return left;
}
bool isLevel(const std::vector<int16_t> &heard, int16_t level) {
    return std::all_of(heard.begin(), heard.end(), [level](int16_t s) { return std::abs(s - level) <= 1; });
}

void testNames(const stdfs::path &tmp) {
    for (const char *inside : {"a.mid", "music/a b.mid", "\xd0\x9d.mid", "\xef\xbf\xbd.mid"})
        CHECK(staysInFolder(inside));
    for (const char *outside : {"", "..", "../a", "a/../../b", "/a", "a/", "a//b/", "c:a", "a\\b", "\xff.mid", "\xc3",
                                "\xed\xa0\x80", "\xc0\xaf", "\xf0\x90\x80x", "\xf8\x88\x80\x80"})
        if (staysInFolder(outside))
            test::fail("stays in the folder: " + fs::toLower(outside));
    CHECK(staysInFolder(std::string(250, 'a')) && !staysInFolder(std::string(251, 'a')));
    CHECK(staysInFolder("a/b/c/d/e/f.mid") && !staysInFolder("a/b/c/d/e/f/g.mid"));

    for (const char *file : {"b.mid", "Music/A.MID", "music/c.ogg", "music/d.txt", "sounds/won.wav", "Sounds/x.wav",
                             "a/b/c/d/e/f/g/deep.mid"})
        write(tmp / file, {1});
    // Not on Windows, where no file can have such a name.
    std::ofstream(tmp / "a:b.mid") << "x";
    const std::vector<std::string> found = filesIn(tmp, tuneEndings(), kSoundsFolder);
    CHECK(found.size() == 3 && std::count(found.begin(), found.end(), "Music/A.MID") == 1 &&
          std::count(found.begin(), found.end(), "music/c.ogg") == 1 && found[0] == "b.mid");
    CHECK(filesIn(tmp / "missing", tuneEndings()).empty());
    CHECK(isThere(tmp, "MUSIC/a.mid") && isThere(tmp, "b.MID") && !isThere(tmp, "music/b.mid"));
}

void testTunes(const stdfs::path &tmp) {
    const auto error = [&](const char *name, const std::vector<uint8_t> &data) {
        write(tmp / name, data);
        Tune tune;
        const Error err = loadTune(tmp / name, tune);
        return err ? err.message : tune.notes ? "notes" : tune.recording ? "a recording" : "nothing";
    };
    CHECK(error("a.mid", midi()) == "notes" && error("a.RMI", midi()) == "notes");
    CHECK(error("a.wav", flatWav(100, 10)) == "a recording" && error("b.wav", flatWav(100, 10, 2)) == "a recording");
    // By its contents, whatever it says it is.
    CHECK(error("a.ogg", flatWav(100, 10)) == "a recording");
    for (const char *name : {"bad.mid", "bad.ogg", "bad.wav", "bad.mp3", "bad.flac"})
        for (const std::vector<uint8_t> &data : {std::vector<uint8_t>{}, {1, 2, 3}, std::vector<uint8_t>(5000, 0x55)})
            if (const std::string what = error(name, data); what == "notes" || what == "a recording")
                test::fail(std::string(name) + " is read");
    CHECK(error("none.wav", flatWav(0, 0)) == "there's no sound in it");
    CHECK(error("long.wav", flatWav(1, 10 * 60 * 48000 + 1)) == audio::kTooLong);
    CHECK(error("large.mid", std::vector<uint8_t>((1 << 20) + 1)) == "it's too large: 1 MB at most");
    CHECK(error("missing/../gone.wav", {}) != "a recording");
    Tune tune;
    CHECK(loadTune(tmp / "nowhere.mid", tune).message == "it can't be read");

    // Every channel is played: a tune with notes on the 13th isn't one for Windows 3.1, with its music twice.
    write(tmp / "all.mid", midi({0, 0x9c, 60, 100, 96, 0x8c, 60, 0}));
    CHECK(!loadTune(tmp / "all.mid", tune) && tune.notes);
    CHECK(std::any_of(tune.notes->events.begin(), tune.notes->events.end(),
                      [](const audio::MidiEvent &e) { return e.channel() == 12; }));
}

void testMusic(const stdfs::path &tmp) {
    HeadlessSystem sys;
    audio::Mixer mixer(kRate);
    write(tmp / "music" / "one.wav", flatWav(1000, 100));
    write(tmp / "two.wav", flatWav(2000, 100));
    write(tmp / "notes.mid", midi());
    write(tmp / "bad.ogg", {1, 2, 3});
    {
        Music music(sys, &mixer, tmp, {});
        CHECK(isLevel(heard(mixer, 50), 0));
        music.play("music/one.wav");
        CHECK(isLevel(heard(mixer, 350), 1000)); // over and over
        const bool goesOn = isLevel(heard(mixer, 10), 1000);
        music.play("music/one.wav");
        CHECK(goesOn && mixer.isTypePlaying(audio::SoundType::kMusic));
        music.play("two.wav");
        CHECK(isLevel(heard(mixer, 50), 2000));
        for (const char *none : {"bad.ogg", "missing.mid", ""}) {
            music.play("two.wav");
            music.play(none);
            CHECK(isLevel(heard(mixer, 50), 0) && music.problem().empty() == (*none == 0));
        }
        // A file that's been changed is read again.
        write(tmp / "two.wav", flatWav(3000, 100));
        stdfs::last_write_time(tmp / "two.wav", stdfs::last_write_time(tmp / "two.wav") + std::chrono::seconds(5));
        music.play("two.wav");
        CHECK(isLevel(heard(mixer, 50), 3000));
        // So is one asked for already, if it's said so; and one that couldn't be played.
        write(tmp / "two.wav", flatWav(4000, 100));
        stdfs::last_write_time(tmp / "two.wav", stdfs::last_write_time(tmp / "two.wav") + std::chrono::seconds(9));
        music.play("two.wav");
        CHECK(isLevel(heard(mixer, 50), 3000));
        music.refresh();
        music.play("two.wav");
        CHECK(isLevel(heard(mixer, 30), 4000));
        write(tmp / "steps.wav", {1, 2, 3});
        music.play("steps.wav");
        CHECK(!music.problem().empty());
        write(tmp / "steps.wav", flatWav(5000, 100));
        music.refresh();
        music.play("steps.wav");
        CHECK(music.problem().empty() && isLevel(heard(mixer, 30), 5000));
        // Notes, played past their end.
        music.play("notes.mid");
        const auto sounds = [](const std::vector<int16_t> &s) {
            return std::any_of(s.begin(), s.end(), [](int16_t v) { return std::abs(v) > 100; });
        };
        CHECK(sounds(heard(mixer, kRate / 4)));
        (void)heard(mixer, kRate * 3 / 4);
        CHECK(sounds(heard(mixer, kRate / 2)));
    }
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    Music none(sys, nullptr, tmp, {});
    none.play("two.wav");
}

void testSounds(const stdfs::path &tmp) {
    audio::Mixer mixer(kRate);
    int written = 0;
    write(tmp / "sounds" / "GEM.wav", flatWav(1234, 200));
    CHECK(!Sounds::writeOwn(tmp, written) && written == 15);
    CHECK(Sounds::problems(tmp).empty() && !stdfs::exists(tmp / "sounds" / "gem.WAV"));
    CHECK(!Sounds::writeOwn(tmp, written) && written == 0);
    Sounds sounds(mixer, tmp);
    sounds.play(happening::kGem);
    CHECK(isLevel(heard(mixer, 150), 1234));
    // A new one cuts the last short, and the first of several is heard.
    write(tmp / "sounds" / "Died.wav", flatWav(4321, 200));
    stdfs::remove(tmp / "sounds" / "died.wav");
    write(tmp / "sounds" / "Died.wav", flatWav(4321, 200));
    sounds.reload();
    sounds.play(happening::kGem | happening::kDied);
    CHECK(isLevel(heard(mixer, 150), 4321));

    write(tmp / "sounds" / "explosion.wav", flatWav(1, 10));
    write(tmp / "sounds" / "won.ogg", {1, 2, 3});
    stdfs::remove(tmp / "sounds" / "won.wav");
    write(tmp / "sounds" / "key.ogg", flatWav(1, 10));
    write(tmp / "sounds" / "notes.txt", {1});
    write(tmp / "sounds" / "loud" / "gem.wav", flatWav(1, 10));
    write(tmp / "sounds" / "loud" / "bell.wav", flatWav(1, 10));
    const std::vector<std::string> wrong = Sounds::problems(tmp);
    CHECK(wrong.size() == 4 && wrong[0] == "sounds/explosion.wav: no sound of the game has that name" &&
          wrong[1] == "sounds/key.wav: there's another file for the same sound" &&
          wrong[2].starts_with("sounds/won.ogg: ") && wrong[3].starts_with("sounds/loud/gem.wav: "));
    // What can't be used is the engine's, as with no file at all.
    sounds.reload();
    sounds.play(happening::kWon);
    CHECK(!isLevel(heard(mixer, 150), 0));
    // One of a designer's own is never written over: not among very many, nor in a folder named in another case.
    write(tmp / "many" / "Sounds" / "gem.wav", flatWav(1234, 200));
    CHECK(!Sounds::writeOwn(tmp / "many", written) && written == 15);
    for (int i = 0; i < 2000; ++i)
        write(tmp / "many" / "Sounds" / ("a" + std::to_string(i) + ".wav"), {});
    CHECK(!Sounds::writeOwn(tmp / "many", written) && written == 0);
    audio::Mixer quiet(kRate);
    Sounds many(quiet, tmp / "many");
    many.play(happening::kGem);
    CHECK(isLevel(heard(quiet, 150), 1234));
    Sounds engines(mixer, tmp / "nowhere");
    engines.tick();
    CHECK(!isLevel(heard(mixer, 50), 0));
}

void testPackMusic(const stdfs::path &tmp) {
    CHECK(!createPack(tmp, "Game"));
    Pack pack;
    CHECK(!Pack::load(tmp, pack) && pack.titleTune().empty() && pack.levelTune(0).empty());
    pack.levels.push_back({"levels/two.txt", startingLevel(), "own.mid"});
    pack.levels.push_back({"levels/three.txt", startingLevel(), kNoMusic});
    CHECK(!pack.saveLevel(1) && !pack.saveLevel(2));
    pack.music = "music/title.mid";
    CHECK(!pack.saveList());
    Pack read;
    CHECK(!Pack::load(tmp, read) && read.titleTune() == "music/title.mid");
    CHECK(read.levelTune(0) == "music/title.mid" && read.levelTune(1) == "own.mid" && read.levelTune(2).empty());

    // It's played without them; the launcher says so, and doesn't call the game damaged.
    CHECK(Pack::missingFiles(tmp) == std::vector<std::string>({"music/title.mid", "own.mid"}));
    const MetaEngine *engine = findEngine("tilepuzzle");
    CHECK(engine && engine->verifyGameFiles("tilepuzzle", tmp).ok);
    CHECK(engine && engine->missingContent("tilepuzzle", tmp).find("music/title.mid, own.mid.") != std::string::npos);
    write(tmp / "music" / "title.mid", midi());
    write(tmp / "own.mid", midi());
    CHECK(engine && engine->missingContent("tilepuzzle", tmp).empty());

    // Only so many are looked for, however many a list has.
    std::string list = "tilepuzzle pack 1\n";
    write(tmp / "abcdefghij.mid", midi());
    for (int i = 0; i < 1000; ++i) {
        std::string file = "abcdefghij.mid";
        for (int bit = 0; bit < 10; ++bit)
            file[size_t(bit)] = char(file[size_t(bit)] - (i >> bit & 1 ? 'a' - 'A' : 0));
        list += "level: " + std::to_string(i) + "\nmusic: " + file + "\n";
    }
    CHECK(!writeTextFile(tmp / "many" / kPackFile, list + "level: last\nmusic: gone.mid\n"));
    write(tmp / "many" / "abcdefghij.mid", midi());
    CHECK(Pack::missingFiles(tmp / "many").empty());

    // A list the engine wouldn't read isn't written.
    pack.music = "../elsewhere.mid";
    CHECK(pack.saveList().message.ends_with("a tune has to be in the game's folder"));
    pack.music = " a.mid";
    CHECK(pack.saveList().message == "a file has a name that a game's list can't hold");
    CHECK(!Pack::load(tmp, read) && read.titleTune() == "music/title.mid");
}

} // namespace

static const reluva::test::Suite kSuite("tilepuzzle.unit.audio",
                                        {
                                            {"names", [](const auto &tmp) { testNames(tmp); }},
                                            {"tunes", [](const auto &tmp) { testTunes(tmp); }},
                                            {"music", [](const auto &tmp) { testMusic(tmp); }},
                                            {"sounds", [](const auto &tmp) { testSounds(tmp); }},
                                            {"a game's tunes", [](const auto &tmp) { testPackMusic(tmp); }},
                                        });
