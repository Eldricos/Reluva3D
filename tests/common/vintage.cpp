// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// An old card's output stage on the mix (audio::VintageStage), as a game
// hears it through the Mixer: the DAC's steps, the filter taking the
// highs, the hiss, one side for both on a mono card, the same each run,
// and the setting and its row.
//
//   reluva-tests common.unit.vintage

#include "audio/game_audio.h"
#include "audio/mixer.h"
#include "audio/vintage.h"
#include "common/headless_system.h"
#include "common/maths.h"
#include "common/settings.h"
#include "gui/launcher_parts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;

// A sine of `hz` at `level`, in one channel or both.
std::shared_ptr<const audio::Sound> tone(double hz, int level, int frames, int channels = 1) {
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = kRate;
    sound->channels = channels;
    for (int f = 0; f < frames; ++f) {
        const auto s = int16_t(level * maths::sin(2 * kPi * hz * f / kRate));
        sound->samples.push_back(s);
        if (channels == 2)
            sound->samples.push_back(0); // the right silent
    }
    return sound;
}

// The mix of `sound` through `character`: `frames` stereo frames.
std::vector<int16_t> heard(const std::optional<audio::Vintage> &character,
                           const std::shared_ptr<const audio::Sound> &sound, int frames) {
    audio::Mixer mixer(kRate);
    mixer.setVintage(character);
    if (sound)
        mixer.play(sound, audio::SoundType::kEffects);
    std::vector<int16_t> out(size_t(frames) * 2);
    mixer.mix(out.data(), frames);
    return out;
}

// The loudest of one side from `from` on.
int peak(const std::vector<int16_t> &out, size_t from, int side = 0) {
    int most = 0;
    for (size_t i = from * 2 + size_t(side); i < out.size(); i += 2)
        most = std::max(most, std::abs(int(out[i])));
    return most;
}

const audio::Vintage &character(const char *id) {
    static std::vector<audio::Vintage> kept;
    kept.push_back(*audio::vintageFromSetting(id));
    return kept.back();
}

// None leaves the mix as it is; each character changes it.
void testOff() {
    const auto sound = tone(500, 8000, 2000);
    const std::vector<int16_t> plain = heard(std::nullopt, sound, 2000);
    CHECK(peak(plain, 0) > 7900);
    for (const audio::Vintage &c : audio::vintageCharacters())
        CHECK(heard(c, sound, 2000) != plain);
    CHECK(!audio::vintageFromSetting("off") && !audio::vintageFromSetting("") && !audio::vintageFromSetting("SB16"));
    for (const audio::Vintage &c : audio::vintageCharacters())
        CHECK(audio::vintageFromSetting(c.id) && audio::vintageFromSetting(c.id)->name == c.name);
}

// An 8-bit card's steps: a level between two of them heard at the one
// below, give or take the hiss, once the filter has settled.
void testSteps() {
    auto level = std::make_shared<audio::Sound>();
    level->rate = kRate;
    level->channels = 1;
    level->samples.assign(4000, 1000);
    audio::Vintage eight = character("sbpro");
    eight.hissDb = -200;
    const std::vector<int16_t> out = heard(eight, level, 4000);
    CHECK(std::abs(out[2 * 3999] - 768) <= 1); // 1000's step is 3 of 256
    audio::Vintage sixteen = character("sb16");
    sixteen.hissDb = -200;
    CHECK(std::abs(heard(sixteen, level, 4000)[2 * 3999] - 1000) <= 1);
}

// The filter: a high tone far quieter than a low one.
void testFilter() {
    const audio::Vintage &c = character("sb20");
    const int low = peak(heard(c, tone(300, 8000, 4000), 4000), 2000);
    const int high = peak(heard(c, tone(15000, 8000, 4000), 4000), 2000);
    CHECK(low > 7000 && high < low / 4);
}

// A mono card gives both sides the same; a stereo one keeps them apart.
void testMono() {
    const auto left = tone(500, 8000, 2000, 2);
    const std::vector<int16_t> mono = heard(character("sb20"), left, 2000);
    const std::vector<int16_t> stereo = heard(character("sbpro"), left, 2000);
    CHECK(peak(mono, 1000, 0) > 2000 && peak(mono, 1000, 1) > 2000);
    CHECK(peak(stereo, 1000, 0) > 6000 && peak(stereo, 1000, 1) < 100);
}

// Silence heard as hiss, within its level, and the same each time.
void testHiss() {
    for (const audio::Vintage &c : audio::vintageCharacters()) {
        const std::vector<int16_t> hiss = heard(c, nullptr, 4000);
        const int most = int(32767 * maths::pow(10.0, c.hissDb / 20));
        CHECK(peak(hiss, 0) > 0 && peak(hiss, 0) <= most + 1);
        CHECK(hiss == heard(c, nullptr, 4000));
    }
}

// A game's settings give it, through GameAudio, and the launcher offers each.
void testSetting() {
    struct Device : HeadlessSystem {
        Error startAudio(AudioCallback callback) override {
            pulled = std::move(callback);
            return Error::success();
        }
        void stopAudio() override { pulled = nullptr; }
        int audioRate() const override { return kRate; }
        AudioCallback pulled;
    };
    Device device;
    audio::GameAudio sound(device, {{settings::kSoundCharacter, "sb16"}});
    std::vector<int16_t> out(2 * 512);
    CHECK(device.pulled != nullptr);
    if (device.pulled)
        device.pulled(out.data(), 512);
    CHECK(peak(out, 0) > 0); // its hiss over no sound at all
    const std::vector<GameOption> &rows = launcher_parts::sharedSettings();
    const auto row = std::find_if(rows.begin(), rows.end(),
                                  [](const GameOption &o) { return o.key == std::string(settings::kSoundCharacter); });
    CHECK(row != rows.end());
    if (row == rows.end())
        return;
    CHECK(row->label == "Vintage Sound" && row->choices.size() == audio::vintageCharacters().size() + 1);
    CHECK(row->choices.front().first == "off" && row->choices[3].second == "Like a Sound Blaster 16");
}

const test::Suite kSuite("common.unit.vintage", {
                                                    {"off", [](const std::filesystem::path &) { testOff(); }},
                                                    {"steps", [](const std::filesystem::path &) { testSteps(); }},
                                                    {"filter", [](const std::filesystem::path &) { testFilter(); }},
                                                    {"mono", [](const std::filesystem::path &) { testMono(); }},
                                                    {"hiss", [](const std::filesystem::path &) { testHiss(); }},
                                                    {"setting", [](const std::filesystem::path &) { testSetting(); }},
                                                });

} // namespace
