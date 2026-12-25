// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid's sound, on made-up data: who has the speaker, the music
// on it and on an AdLib, the keys that turn them off, and when each starts.

#include "engines/noid/game/game_sound.h"
#include "engines/noid/game/session.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <span>

using namespace reluva;
using namespace reluva::noid;

namespace {

constexpr int kRate = 44100;
constexpr int64_t kSecond = 1000000;
constexpr int64_t kTick = 54926; // a tick of the PC's clock, and a little

// How many times a second the sound rises through its middle.
int pitch(std::span<const int16_t> sound) {
    int rises = 0;
    for (size_t i = 1; i < sound.size(); ++i)
        rises += sound[i - 1] < 0 && sound[i] >= 0;
    return sound.empty() ? 0 : int(std::lround(double(rises) * kRate / double(sound.size())));
}

int loudest(std::span<const int16_t> sound) {
    int most = 0;
    for (const int16_t s : sound)
        most = std::max(most, std::abs(int(s)));
    return most;
}

// Past what was still on its way to the listener.
std::span<const int16_t> settled(std::span<const int16_t> sound) {
    return sound.subspan(size_t(kRate) / 5);
}

// A song for each floor, A and up; and tunes of 1000 Hz, silence and 2000 Hz, six ticks each.
GameData makeSoundData() {
    GameData data = test::makeNoidData();
    audio::AdLibInstrument instrument{};
    for (const size_t op : {size_t(0), size_t(13)}) {
        instrument[op + 1] = 1;  // the note's own pitch
        instrument[op + 3] = 15; // at once,
        instrument[op + 5] = 1;  // and held
        instrument[op + 7] = 15;
    }
    instrument[8] = 63; // the first operator is silent
    data.instruments = {instrument};
    for (int n = 0; n < kSongs; ++n) {
        audio::AdLibSong &song = data.songs.emplace_back();
        song.ticksPerBeat = 240;
        song.beatsPerMeasure = 4;
        song.beatsPerMinute = 120;
        // Held for two seconds.
        song.events = {0, 0xc0, 0,   0, 0x90, uint8_t(69 + n), 127, 0xf8, 0xf8, 0xf8, 0xf8, 0, 0x80, uint8_t(69 + n),
                       0, 0,    0xfc};
        data.tables.tunes[size_t(n)] = {{1193, 6}, {0, 6}, {597, 6}, {0, 1}};
    }
    return data;
}

// The game's sound by itself, as it's heard.
struct Heard {
    explicit Heard(MusicDevice device) : sound(&mixer, data, device) {}

    // Lets time pass, and gives what's heard in it.
    std::vector<int16_t> pass(int64_t micros) {
        sound.pass(micros);
        const int64_t before = _time * kRate / kSecond;
        _time += micros;
        const size_t frames = size_t(_time * kRate / kSecond - before);
        std::vector<int16_t> both(frames * 2);
        mixer.mix(both.data(), int(frames));
        std::vector<int16_t> left(frames);
        for (size_t i = 0; i < frames; ++i)
            left[i] = both[i * 2];
        return left;
    }
    // The same some time in, when what was before is out of the way.
    std::vector<int16_t> passMore(int64_t micros) {
        pass(200000);
        return pass(micros);
    }

    GameData data = makeSoundData();
    audio::Mixer mixer{kRate};
    GameSound sound;

private:
    int64_t _time = 0;
};

void testTones(const std::filesystem::path &) {
    Heard heard(MusicDevice::kAdLib);
    CHECK(loudest(heard.pass(kSecond)) == 0);
    heard.sound.tone(1000);
    CHECK(std::abs(pitch(heard.passMore(kSecond)) - 1000) <= 3);
    heard.sound.tone(2700);
    CHECK(std::abs(pitch(heard.passMore(kSecond)) - 2700) <= 6);
    // Too low a one leaves the last.
    heard.sound.tone(18);
    CHECK(std::abs(pitch(heard.pass(kSecond)) - 2700) <= 6);
    heard.sound.quiet();
    CHECK(loudest(heard.passMore(kSecond)) < 50);

    // Turned off, there's none; the music has nothing to do with it.
    heard.sound.tone(1000);
    heard.sound.obey(Command::kTones);
    CHECK(!heard.sound.tonesOn() && heard.sound.musicOn() && loudest(heard.passMore(kSecond)) < 50);
    heard.sound.tone(1000);
    CHECK(loudest(heard.pass(kSecond)) < 50);
    heard.sound.obey(Command::kTones);
    heard.sound.tone(1000);
    CHECK(std::abs(pitch(heard.passMore(kSecond)) - 1000) <= 3);
}

void testSamples(const std::filesystem::path &) {
    Heard heard(MusicDevice::kSpeaker);
    // A second and a quarter of 518 Hz: 16 bits out, 16 back.
    SpeakerSound sample;
    for (int i = 0; i < 648; ++i)
        sample.insert(sample.end(), {0xff, 0xff, 0, 0});
    heard.sound.play(0);
    const int64_t length = heard.sound.sample(sample);
    CHECK(length > 1250000 && length < 1252000);
    // It has the speaker to itself, and leaves it off. The tune has gone on, and is heard from its next note.
    CHECK(std::abs(pitch(settled(heard.pass(length))) - 518) <= 3);
    CHECK(loudest(settled(heard.pass(1800000 - length))) < 50);
    heard.pass(kSecond / 10);
    CHECK(std::abs(pitch(heard.pass(kSecond / 10)) - 1998) <= 40);
    // Off, the game waits a millisecond for two bytes, and the tune is heard.
    heard.sound.obey(Command::kSamples);
    CHECK(heard.sound.sample(sample) == 1296000);
}

void testTune(const std::filesystem::path &) {
    Heard heard(MusicDevice::kSpeaker);
    const auto note = [&] { return pitch(settled(heard.pass(6 * kTick))); };
    heard.sound.play(0);
    heard.pass(kTick);
    CHECK(std::abs(note() - 1000) <= 20 && note() < 60 && std::abs(note() - 1998) <= 40);
    heard.pass(kTick); // its end
    CHECK(std::abs(note() - 1000) <= 20);
    // A tone takes the speaker until the next note.
    heard.sound.tone(500);
    CHECK(std::abs(note() - 500) <= 20 || note() < 60);

    // Off, it stops where it is, and goes on from there.
    heard.sound.play(0);
    heard.pass(kTick);
    note();
    heard.sound.obey(Command::kMusic);
    CHECK(!heard.sound.musicOn() && loudest(settled(heard.pass(30 * kTick))) < 50);
    heard.sound.resumeMusic(); // as a floor does, but it's off
    CHECK(loudest(heard.pass(30 * kTick)) < 50);
    heard.sound.obey(Command::kMusic);
    CHECK(note() < 60 && std::abs(note() - 1998) <= 40);

    // Clipped, a note lasts a tick.
    heard.sound.obey(Command::kClipTunes);
    heard.sound.play(0);
    heard.pass(2 * kTick + 80000);
    CHECK(loudest(settled(heard.pass(5 * kTick))) < 100);
}

void testSongs(const std::filesystem::path &) {
    Heard heard(MusicDevice::kAdLib);
    heard.sound.play(0);
    CHECK(std::abs(pitch(heard.passMore(kSecond)) - 440) <= 6);
    heard.sound.play(3);
    CHECK(std::abs(pitch(heard.passMore(kSecond)) - 523) <= 8);
    // The speaker is another matter.
    heard.sound.quiet();
    CHECK(std::abs(pitch(heard.pass(kSecond / 2)) - 523) <= 10);
    heard.sound.holdMusic();
    CHECK(loudest(heard.passMore(kSecond)) < 50);
    // Another floor's, while the music is off, is the one that's heard later.
    heard.sound.obey(Command::kAllSound);
    CHECK(!heard.sound.musicOn() && !heard.sound.tonesOn());
    heard.sound.play(12);
    CHECK(loudest(heard.passMore(kSecond)) < 50);
    heard.sound.obey(Command::kAllSound);
    CHECK(heard.sound.tonesOn() && std::abs(pitch(heard.passMore(kSecond)) - 880) <= 12);
    // One there isn't.
    heard.sound.play(kSongs);
    CHECK(loudest(heard.passMore(kSecond)) < 50);
}

// The game held up, or the sound card slow: neither stays silent, or falls ever further behind.
void testKeepingUp(const std::filesystem::path &) {
    const GameData data = makeSoundData();
    audio::Mixer mixer(kRate);
    GameSound sound(&mixer, data, MusicDevice::kAdLib);
    std::vector<int16_t> out(size_t(kRate) * 2 * 2);
    sound.tone(1000);
    sound.pass(kSecond / 10);
    mixer.mix(out.data(), kRate); // ten times what there is
    sound.pass(kSecond / 10);
    mixer.mix(out.data(), kRate / 10);
    CHECK(loudest(std::span(out).first(kRate / 5)) > 1000);
    for (int i = 0; i < 100; ++i) {
        sound.pass(kSecond / 10);
        mixer.mix(out.data(), kRate / 20);
    }
    // No more than a third of a second is left to hear.
    sound.quiet();
    sound.pass(kSecond / 10);
    mixer.mix(out.data(), kRate / 2);
    mixer.mix(out.data(), kRate / 2);
    CHECK(loudest(std::span(out).first(kRate)) < 50);
}

// What the game's rules ask for.
void testRules(const std::filesystem::path &) {
    test::NoidPlay play;
    CHECK(play.host.song == 0);
    play.data.tables.floors[2].phones = {{1, 150, PhoneKind::kClue}};
    play.data.tables.floors[2].doors = {};
    play.start(2);
    CHECK(play.host.song == 2);
    // A new floor's points, by nines but for the first 62; then the phone's two tones by turns.
    std::vector<int> pitches;
    for (int i = 0; i < 40; ++i) {
        play.step();
        pitches.push_back(play.host.pitch);
    }
    CHECK(std::vector<int>(pitches.begin(), pitches.begin() + 4) == (std::vector<int>{2700, 3900, 4100, 2700}));
    const auto heardOne = [&](int hz) { return std::ranges::count(pitches, hz) > 2; };
    CHECK(heardOne(2000) && heardOne(3000) && heardOne(0));
    // The pizza lost, the same song goes on.
    play.host.song = -1;
    play.p.storey = -5;
    play.step();
    CHECK(play.host.count("lost") == 1 && play.host.song == -1);
    // The lock's tone falls as it opens.
    Floor &floor = play.data.tables.floors[size_t(kLockedDoorFloor)];
    floor.phones = {{kLockedDoorStorey, 150, PhoneKind::kComputer}};
    floor.doors.shutLeft[size_t(kLockedDoorStorey - 1)] = true;
    play.start(kLockedDoorFloor);
    play.p.storey = kLockedDoorStorey;
    play.p.y = play.data.tables.storeyY[size_t(kLockedDoorStorey - 1)];
    CHECK(play.until([&] { return play.game.status().score == 150; }) > 0);
    play.step();
    CHECK(play.host.pitch == 0);
    play.host.typed = play.game.code();
    play.step({Command::kUse});
    CHECK(play.host.pitch == 27 * 275);
    play.step();
    CHECK(play.host.pitch == 26 * 275);
}

// A whole session, by ear: the title's song, the keys, and the pause.
void testSession(const std::filesystem::path &) {
    const GameData data = makeSoundData();
    test::NoidPlayer system;
    audio::Mixer mixer(kRate);
    system.mixer = &mixer;
    system.press(20000, key::kSpace); // from the credits' second time round, or the title
    system.press(30000, key::kEscape);
    system.press(34000, key::kSpace);
    system.press(38000, 's');
    system.press(42000, key::kF1 + 8);
    system.press(46000, key::kF1 + 2);
    system.add(50000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    {
        Session session(console, data, 1, &mixer, MusicDevice::kAdLib);
        session.run();
        CHECK(session.playing() || session.game().floor() == kStreet);
        CHECK(mixer.isTypePlaying(audio::SoundType::kMusic));
    }
    // It leaves nothing behind.
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic) && !mixer.isTypePlaying(audio::SoundType::kEffects));
    const auto at = [&](double from, double to) {
        std::vector<int16_t> left;
        for (size_t i = size_t(from * kRate); i < size_t(to * kRate); ++i)
            left.push_back(system.heard[i * 2]);
        return left;
    };
    CHECK(std::abs(pitch(at(3, 5)) - 440) <= 6);
    CHECK(loudest(at(29, 30)) > 1000 && loudest(at(31, 33.9)) < 50 && loudest(at(35, 37.9)) > 1000);
    CHECK(loudest(at(39, 41.9)) < 50 && loudest(at(43, 45.9)) > 1000 && loudest(at(47, 49.9)) < 50);
}

// The last scene has its own, which starts once it's shown.
void testLastSong(const std::filesystem::path &) {
    GameData data = makeSoundData();
    data.tables.floors[1].keys = {{160, 150}, {164, 150}, {168, 150}};
    data.tables.floors[1].phones = {{1, 150, PhoneKind::kLastDoor}};
    // Heard for 18 ticks in 19, as a tune's end is silent.
    data.tables.tunes[1] = {{1193, 18}, {0, 1}};
    data.tables.tunes[12] = {{796, 18}, {0, 1}};
    test::NoidPlayer system;
    audio::Mixer mixer(kRate);
    system.mixer = &mixer;
    system.press(8000, key::kReturn);
    system.press(16000, key::kSpace); // from the box
    system.press(24000, key::kReturn);
    system.press(24500, key::kReturn);
    system.add(60000, EventType::kQuit);
    Console console(system);
    CHECK(!console.open());
    Session session(console, data, 1, &mixer, MusicDevice::kSpeaker);
    session.run(1);
    CHECK(session.game().won());
    const auto second = [&](size_t n) {
        std::vector<int16_t> left;
        for (size_t i = n * kRate; i < (n + 1) * kRate; ++i)
            left.push_back(system.heard[i * 2]);
        return pitch(left);
    };
    CHECK(std::abs(second(7) - 950) <= 60 && std::abs(second(58) - 1425) <= 80);
}

} // namespace

static const test::Suite kSuite("noid.unit.sound", {{"tones", testTones},
                                                    {"samples", testSamples},
                                                    {"tune", testTune},
                                                    {"songs", testSongs},
                                                    {"keeping up", testKeepingUp},
                                                    {"rules", testRules},
                                                    {"session", testSession},
                                                    {"last song", testLastSong}});
