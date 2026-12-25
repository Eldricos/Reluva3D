// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: what sounds are said to be, how they're heard from
// where they are, music, and what a map has to sound by itself.

#include "engines/zero/media/music_player.h"
#include "engines/zero/media/sound_player.h"
#include "engines/zero/media/sound_settings.h"
#include "engines/zero/media/sound_space.h"
#include "engines/zero/swbf/map_sounds.h"

#include "audio/mixer.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <cmath>
#include <fstream>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr int kRate = 1000;

bool near(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

ConfigItem item(const char *name, std::vector<uint32_t> values, std::vector<ConfigItem> items = {}) {
    ConfigItem out;
    out.name = hashName(name);
    out.values = std::move(values);
    out.items = std::move(items);
    return out;
}

ConfigItem number(const char *name, float value) {
    return item(name, {std::bit_cast<uint32_t>(value)});
}

ConfigItem named(const char *name, const char *value) {
    return item(name, {hashName(value)});
}

uint32_t bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

/** A bank of "one" and "two" and a stream "band" of "slow" and "quick", a second each. */
std::filesystem::path writtenSounds(const std::filesystem::path &tmp) {
    const auto h = [](const char *name) { return hashName(name); };
    const auto sample = [&](const char *name, uint32_t size, uint32_t frames) {
        return u32s({h("Sample"), h("ID"), h(name), h("Frequency"), kRate, h("Size"), size, 0x1d48feef, frames,
                     h("SampleEnd")});
    };
    constexpr uint32_t kPcm = kRate * 2;
    const Data bankInfo = join({u32s({h("Name"), h("bank"), h("Format"), kFormatPcm, h("SampleInfo")}),
                                sample("one", kPcm, kRate), sample("two", kPcm, kRate), u32s({0})});
    Data loud;
    for (int i = 0; i < kRate * 2; ++i)
        loud = join({loud, u16s({10000})});
    constexpr uint32_t kBlocks = 16; // of 36 bytes for 64 samples
    const Data streamInfo =
        join({u32s({h("Name"), h("band"), h("Format"), kFormatAdpcm, h("NumChannels"), 1, h("SegmentInfo")}),
              sample("slow", kBlocks * 36, kBlocks * 64), sample("quick", kBlocks * 36, kBlocks * 64), u32s({0})});
    const Data file = chunk(
        tag("ucfb"),
        join({chunk(0x5e262256, chunk(h("SampleBank"), join({chunk(h("Info"), bankInfo), chunk(h("Data"), loud)}))),
              chunk(h("StreamList"), chunk(h("Stream"), join({chunk(h("Info"), streamInfo),
                                                              chunk(h("Data"), Data(size_t(kBlocks) * 72))})))}));
    std::filesystem::create_directories(tmp);
    const std::filesystem::path path = tmp / "sounds.lvl";
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    return path;
}

ConfigItem sound(const char *name, const char *sample, std::vector<ConfigItem> more = {}) {
    more.push_back(named("Name", name));
    more.push_back(item("SampleList", {}, {item("Sample", {hashName(sample), bits(1)})}));
    return item("SoundProperties", {}, std::move(more));
}

ConfigItem stream(const char *name, const char *piece, std::vector<ConfigItem> more = {}) {
    more.push_back(named("Name", name));
    more.push_back(named("Stream", "band"));
    more.push_back(item("SegmentList", {}, {item("Segment", {hashName(piece), bits(1)})}));
    return item("SoundStreamProperties", {}, std::move(more));
}

ConfigItem all(std::vector<ConfigItem> items) {
    ConfigItem out;
    out.items = std::move(items);
    return out;
}

/** What the mixer plays next: the loudest on each side. */
std::pair<int, int> heard(audio::Mixer &mixer, int frames = 100) {
    std::vector<int16_t> out(size_t(frames) * 2);
    mixer.mix(out.data(), frames);
    std::pair<int, int> most;
    for (size_t i = 0; i < out.size(); i += 2) {
        most.first = std::max(most.first, std::abs(int(out[i])));
        most.second = std::max(most.second, std::abs(int(out[i + 1])));
    }
    return most;
}

void testSettings(const std::filesystem::path &) {
    SoundSettings settings;
    settings.learn(all({
        sound("plain", "one", {number("Gain", 0.5f), number("Mode3D", 1), number("MaxDistance", 40)}),
        sound("child", "two", {named("Inherit", "plain"), number("Pitch", 2)}),
        sound("plain", "two"),
        sound("orphan", "one", {named("Inherit", "nobody")}),
        item("SoundLayered", {},
             {named("Name", "both"), item("Layer", {hashName("low"), hashName("plain"), bits(0.5f)})}),
        item("ParameterGraph", {},
             {named("Name", "rise"), item("ControlPoint", {bits(0), bits(1)}),
              item("ControlPoint", {bits(10), bits(3)})}),
        item("SoundParameterized", {},
             {named("Name", "engine"), named("SoundLayered", "both"),
              item("Layer", {},
                   {named("Name", "low"),
                    item("ParameterGraph", {hashName("Speed"), hashName("rise"), hashName("Pitch")})})}),
    }));
    const SoundSettings::Sound *child = settings.sound(hashName("child"));
    CHECK(child && child->gain == 0.5f && child->pitch == 2 && child->placed && child->range.maximum == 40);
    CHECK(child && child->parts.size() == 1 && child->parts[0].id == hashName("two"));
    const SoundSettings::Sound *plain = settings.sound(hashName("plain"));
    CHECK(plain && plain->parts[0].id == hashName("one")); // the first of two with one name
    CHECK((settings.missingParents() == std::vector<uint32_t>{hashName("nobody")}));
    const SoundSettings::Sound *both = settings.sound(hashName("both"));
    CHECK(both && both->layers.size() == 1 && both->layers[0].delay == 0.5f);
    const SoundSettings::Sound *engine = settings.sound(hashName("engine"));
    CHECK(engine != nullptr);
    if (!engine)
        return;
    const auto pitch = [&](float speed) {
        return settings.factors(*engine, hashName("low"), {{hashName("Speed"), speed}}).pitch;
    };
    CHECK(pitch(-5) == 1 && pitch(5) == 2 && pitch(50) == 3);
    CHECK(settings.factors(*engine, hashName("high"), {{hashName("Speed"), 5.0f}}).pitch == 1);
    CHECK(settings.factors(*engine, hashName("low"), {}).pitch == 1);
}

void testSpace(const std::filesystem::path &) {
    SoundRange even{0, 10, 110, 200, 0};
    CHECK(gainAt(even, 5) == 1 && gainAt(even, 60) == 0.5f && gainAt(even, 150) == 0);
    SoundRange steep{0, 10, 110, 110, 1};
    CHECK(near(gainAt(steep, 60), 50.0f / 600.0f));
    SoundRange hollow{20, 30, 110, 110, 0};
    CHECK(gainAt(hollow, 10) == 0.5f && gainAt(hollow, 25) == 1);
    CHECK(gainAt({0, 50, 50, 50, 1}, 50) == 1); // no way to fade over

    const SoundListener listener;
    const SpeakerGains ahead = speakersFor(listener, {0, 0, -5});
    CHECK(ahead.left == 0.5f && ahead.right == 0.5f);
    const SpeakerGains right = speakersFor(listener, {5, 0, 0});
    CHECK(right.left == 0 && right.right == 1);
    const SpeakerGains flat = speakersFor(-0.25f);
    CHECK(flat.left == 1 && flat.right == 0.75f);

    SoundPlace coming{{0, 0, -100}, {0, 0, 34.4f}, {}, {}, {}};
    CHECK(near(dopplerOf(listener, coming), 1.1f));
    coming.velocity[2] = 300; // too fast to be a movement
    CHECK(dopplerOf(listener, coming) == 1);
}

void testPlaying(const std::filesystem::path &tmp) {
    audio::Mixer mixer(kRate);
    SoundPlayer player(mixer);
    CHECK(!player.addPacks(writtenSounds(tmp)));
    player.learn(all({
        sound("flat", "one"),
        sound("placed", "one", {number("Mode3D", 1), number("MaxDistance", 100), number("MuteDistance", 100)}),
        sound("rare", "one", {number("PlayInterval", 5)}),
        sound("never", "one", {number("PlayProbability", 0)}),
        item("SoundLayered", {},
             {named("Name", "later"), item("Layer", {hashName("a"), hashName("flat"), bits(0.5f)})}),
        stream("first", "slow"),
        stream("second", "quick"),
    }));
    CHECK(player.play("flat"));
    player.update(0);
    CHECK((heard(mixer) == std::pair(10000, 10000)));
    player.stop("flat");
    player.update(0);

    SoundPlace place;
    place.position = {50, 0, 0};
    const PlayId id = player.play(hashName("placed"), place);
    CHECK(id != kNotPlayed);
    player.update(0);
    const auto [left, right] = heard(mixer);
    CHECK(left == 0 && std::abs(right - 5000) < 50);
    place.position = {0, 0, 0};
    player.move(id, place);
    player.fade(id, 1, 0.5f, 0);
    player.update(0);
    CHECK(std::abs(heard(mixer).first - 2500) < 50);
    player.tune(id, 0.5f, 1);
    player.update(0);
    CHECK(std::abs(heard(mixer).first - 1250) < 50);
    player.stop(id);
    place.position = {200, 0, 0};
    CHECK(player.play(hashName("placed"), place) == kNotPlayed); // too far to be heard

    CHECK(player.play("rare"));
    CHECK(!player.play("rare"));
    player.update(6);
    CHECK(player.play("rare"));
    CHECK(!player.play("never"));

    const PlayId later = player.play(hashName("later"));
    CHECK(player.isPlaying(later) && !player.isPlaying("flat"));
    player.update(0.6f);
    CHECK(player.isPlaying("flat"));

    CHECK(player.play("first"));
    player.playInTurn("second");
    CHECK(player.isPlaying("first") && !player.isPlaying("second"));
    CHECK(player.play("second")); // a stream plays one piece at a time
    CHECK(!player.isPlaying("first") && player.isPlaying("second"));
    player.setStreamsOpen(hashName("band"), 2);
    CHECK(player.play("first"));
    CHECK(player.isPlaying("first") && player.isPlaying("second"));
}

void testVoices(const std::filesystem::path &tmp) {
    audio::Mixer mixer(kRate);
    SoundPlayer player(mixer);
    CHECK(!player.addPacks(writtenSounds(tmp)));
    player.learn(all({sound("quiet", "one", {number("Gain", 0.01f), number("Looping", 1)}),
                      sound("loud", "one", {number("Gain", 0.5f), number("Looping", 1)})}));
    for (int i = 0; i < 40; ++i)
        CHECK(player.play("quiet"));
    CHECK(player.play("loud"));
    player.update(0);
    // The loud one and 31 of the others, each 3 of 256 loud.
    const int most = heard(mixer).first;
    CHECK(most > 5000 + 31 * 100 && most < 5000 + 32 * 120);
}

void testBuses(const std::filesystem::path &tmp) {
    audio::Mixer mixer(kRate);
    SoundPlayer player(mixer);
    CHECK(!player.addPacks(writtenSounds(tmp)));
    player.learn(all({item("Bus", {}, {named("Name", "root"), number("Gain", 1)}),
                      item("Bus", {}, {named("Name", "main"), named("Parent", "root")}),
                      item("Bus", {},
                           {named("Name", "voice"), named("Parent", "root"), named("AttenuateBus", "main"),
                            number("Attenuation", 0.5f), number("AttenuationLeadIn", 1)}),
                      sound("words", "one", {named("Bus", "voice")})}));
    CHECK(player.busGain("main") == 1);
    CHECK(player.play("words"));
    player.update(0.5f);
    CHECK(player.busGain("main") == 0.75f && player.busGain("voice") == 1);
    player.update(1);
    CHECK(player.busGain("main") == 0.5f);
    player.stop("words");
    player.update(0.1f);
    CHECK(player.busGain("main") == 1);
}

void testMusic(const std::filesystem::path &tmp) {
    audio::Mixer mixer(kRate);
    SoundPlayer sounds(mixer);
    CHECK(!sounds.addPacks(writtenSounds(tmp)));
    const auto music = [](const char *name, const char *what, float priority) {
        return item("Music", {},
                    {named("Name", name), named("SoundStream", what), number("Priority", priority),
                     number("FadeOutTime", 1), number("MinPlaybackTime", 2), number("MinInactiveTime", 30)});
    };
    sounds.learn(all({stream("slow", "slow", {number("Looping", 1)}), stream("quick", "quick", {number("Looping", 1)}),
                      music("calm", "slow", 0.2f), music("battle", "quick", 0.8f)}));
    MusicPlayer player(sounds);
    const auto pass = [&](float seconds) {
        player.update(seconds);
        sounds.update(seconds);
    };
    CHECK(!player.start("none"));
    CHECK(player.start("calm"));
    pass(0);
    CHECK(player.isPlaying("calm"));
    CHECK(player.start("battle"));
    pass(1);
    CHECK(player.isPlaying("calm")); // not before its shortest time
    pass(1.5f);
    pass(0.5f);
    CHECK(player.isPlaying("calm")); // fading out
    pass(0.6f);
    CHECK(player.isPlaying("battle") && !player.isPlaying("calm"));
    player.stop("battle");
    pass(0.1f);
    pass(1.1f);
    pass(0);
    CHECK(!player.isPlaying("battle") && !player.isPlaying("calm")); // it rests first
    pass(30);
    CHECK(player.isPlaying("calm"));
}

void testMapSounds(const std::filesystem::path &tmp) {
    World world;
    const auto region = [&](const char *name, float x, float radius) {
        WorldRegion r;
        r.shape = WorldRegion::Shape::kSphere;
        r.name = name;
        r.place = gfx::identity();
        r.place[12] = x;
        r.size = {radius, 0, 0};
        world.regions.push_back(r);
    };
    region("soundstream wind  2.0", 0, 100);
    region("soundstream sea 1", 500, 50);
    region("soundspace cave", 0, 10);
    const std::vector<swbf::MapSound> sounds = swbf::mapSoundsOf(world, Catalog(), 0);
    CHECK(sounds.size() == 2);
    if (sounds.size() != 2)
        return;
    CHECK(sounds[0].sound == hashName("wind") && sounds[0].stream);
    CHECK(sounds[0].place.minimum == 50.0f && sounds[0].place.maximum == 100.0f);

    audio::Mixer mixer(kRate);
    SoundPlayer player(mixer);
    CHECK(!player.addPacks(writtenSounds(tmp)));
    player.learn(all({stream("wind", "slow", {number("Mode3D", 1), number("Looping", 1)}),
                      stream("sea", "quick", {number("Mode3D", 1), number("Looping", 1)})}));
    swbf::MapSounds map(player, sounds);
    SoundListener listener;
    map.update(listener);
    CHECK(map.heard() == 1 && player.isPlaying("wind") && !player.isPlaying("sea"));
    listener.position = {500, 0, 0};
    map.update(listener);
    CHECK(map.heard() == 1 && !player.isPlaying("wind") && player.isPlaying("sea"));
    listener.position = {250, 0, 0};
    map.update(listener);
    CHECK(map.heard() == 0);
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.sounds", {
                                                                {"settings", testSettings},
                                                                {"space", testSpace},
                                                                {"playing", testPlaying},
                                                                {"voices", testVoices},
                                                                {"buses", testBuses},
                                                                {"music", testMusic},
                                                                {"map sounds", testMapSounds},
                                                            });
