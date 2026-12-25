// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: banks of sounds, streams and films, and their sound.

#include "engines/zero/formats/packs.h"

#include "audio/mixer.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/media/sound_player.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr uint32_t kBankOuter = 0x5e262256;

Data madeBank() {
    const auto h = [](const char *name) { return hashName(name); };
    const Data info = u32s({h("Name"),      h("tones"), h("Format"), kFormatPcm,     h("SampleInfo"), //
                            h("Sample"),    h("ID"),    h("low"),    h("Frequency"), 22050,           h("Size"), 4,
                            h("Padding"),   4,
                            h("SampleEnd"), //
                            h("Sample"),    h("ID"),    h("high"),   h("Frequency"), 11025,           h("Size"), 6,
                            h("SampleEnd"), //
                            h("Sample"),    h("ID"),    h("again"),  h("Frequency"), 11025,           h("Size"), 6,
                            h("Alias"),     h("high"),
                            h("SampleEnd"), //
                            h("Sample"),    h("ID"),    h("last"),   h("Frequency"), 11025,           h("Size"), 2,
                            h("SampleEnd"), 0});
    const Data sound = join({u16s({1, 2}), u32s({0}), u16s({100, 200, 300, 400})});
    return chunk(tag("ucfb"),
                 chunk(kBankOuter, chunk(h("SampleBank"), join({chunk(h("Info"), info), chunk(h("Data"), sound)}))));
}

std::filesystem::path written(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    const std::filesystem::path path = tmp / "tones.bnk";
    const Data data = madeBank();
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    return path;
}

void testBank(const std::filesystem::path &tmp) {
    std::vector<Pack> packs;
    CHECK(!findPacks(written(tmp), packs));
    CHECK(packs.size() == 1);
    if (packs.empty())
        return;
    const Pack &pack = packs[0];
    CHECK(pack.kind == Pack::Kind::kBank && pack.hasData && pack.name == hashName("tones"));
    CHECK(pack.items.size() == 4);
    const PackItem *high = pack.find(hashName("high"));
    audio::Sound sound;
    CHECK(high && !loadPackSound(pack, *high, sound));
    CHECK(sound.rate == 11025);
    CHECK((sound.samples == std::vector<int16_t>{100, 200, 300}));
    const PackItem *again = pack.find(hashName("again"));
    CHECK(again && !loadPackSound(pack, *again, sound));
    CHECK((sound.samples == std::vector<int16_t>{100, 200, 300}));
    const PackItem *last = pack.find(hashName("last"));
    CHECK(last && !loadPackSound(pack, *last, sound));
    CHECK((sound.samples == std::vector<int16_t>{400}));
    CHECK(pack.find(hashName("none")) == nullptr);

    Pack broken;
    const Data cut = u32s({hashName("Sample"), hashName("ID"), 1});
    CHECK(bool(readPackInfo(as(hashName("Info"), cut), broken)));
}

void testAdpcm(const std::filesystem::path &) {
    // A block for one channel starting at 1000, whose steps are the smallest.
    Data block = join({u16s({1000}), {0, 0}});
    block.resize(36);
    const std::vector<int16_t> mono = decodeStreamAdpcm(block, 1);
    CHECK(mono.size() == 64);
    CHECK(!mono.empty() && mono.back() == 1000);

    // Two: their starts, then their samples in turn.
    Data two = join({u16s({1000}), {0, 0}, u16s({-500}), {0, 0}});
    two.resize(72);
    const std::vector<int16_t> stereo = decodeStreamAdpcm(two, 2);
    CHECK(stereo.size() == 128);
    CHECK(stereo.size() == 128 && stereo[126] == 1000 && stereo[127] == -500);
}

ConfigItem item(const char *name, std::vector<uint32_t> values, std::vector<ConfigItem> items = {}) {
    ConfigItem out;
    out.name = hashName(name);
    out.values = std::move(values);
    out.items = std::move(items);
    return out;
}

void testPlayer(const std::filesystem::path &tmp) {
    audio::Mixer mixer(44100);
    SoundPlayer player(mixer);
    CHECK(!player.addPacks(written(tmp)));
    ConfigItem settings;
    settings.items.push_back(
        item("SoundProperties", {},
             {item("Name", {hashName("beep")}), item("Looping", {std::bit_cast<uint32_t>(1.0f)}),
              item("SampleList", {}, {item("Sample", {hashName("high"), std::bit_cast<uint32_t>(1.0f)})})}));
    player.learn(settings);
    CHECK(!player.play("nothing"));
    CHECK(player.play("beep"));
    CHECK(player.isPlaying("beep"));
    CHECK(!player.isPlaying("nothing"));
    player.stop("beep");
    CHECK(!player.isPlaying("beep"));
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.packs", {
                                                               {"bank", testBank},
                                                               {"stream ADPCM", testAdpcm},
                                                               {"player", testPlayer},
                                                           });
