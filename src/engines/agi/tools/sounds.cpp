// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's AGI commands that play sounds: what is sent to the sound
// chip or the speaker, to compare with the original's, and what's heard
// (docs/engines/agi/games/mumg/TESTING.md).

#include "audio/wav.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/agi/formats/resources.h"
#include "engines/agi/game/sound_output.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>

namespace {

using namespace reluva;
using namespace reluva::agi;

/** Keeps what's sent, as text: the chip's bytes, and the speaker's waves. */
class WrittenPorts : public SoundPorts {
public:
    std::string line;

    void chip(uint8_t value) override {
        constexpr const char *kDigits = "0123456789abcdef";
        add({kDigits[value >> 4], kDigits[value & 15]});
    }
    void speaker(uint16_t divisor) override { add("speaker " + std::to_string(divisor)); }
    void speakerOff() override { add("speaker off"); }

private:
    void add(const std::string &sent) { line += (line.empty() ? "" : " ") + sent; }
};

int usage(const char *arguments) {
    std::fprintf(stderr, "usage: reluva-tool agi %s\n", arguments);
    return 2;
}

int failed(const std::string &what, const std::string &why) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), why.c_str());
    return 1;
}

Error readSound(const Resources &resources, uint8_t number, std::shared_ptr<const Sound> &out) {
    std::span<const uint8_t> data;
    if (Error err = resources.find(ResourceType::kSound, number, data))
        return err;
    auto sound = std::make_shared<Sound>();
    const Error err = parseSound(data, *sound);
    out = std::move(sound);
    return err;
}

Error openSound(char **argv, std::shared_ptr<const Sound> &out) {
    Resources resources;
    if (Error err = resources.open(argv[2]))
        return err;
    return readSound(resources, uint8_t(tool::parseNumber(argv[3])), out);
}

SoundDevice deviceNamed(std::string_view name) {
    return name == "speaker" ? SoundDevice::kSpeaker : SoundDevice::kTandy;
}

/** Each sixtieth of a second of a sound, as text. */
template<typename Function>
void playThrough(const std::shared_ptr<const Sound> &sound, SoundDevice device, uint8_t quieter, Function take) {
    SoundPlayer player(device);
    player.start(sound);
    while (player.playing()) {
        WrittenPorts ports;
        player.step(quieter, ports);
        take(ports.line);
    }
}

int cmdSounds(int argc, char **argv) {
    if (argc < 3)
        return usage("sounds <game folder>");
    Resources resources;
    if (const Error err = resources.open(argv[2]))
        return failed(argv[2], err.message);
    int damaged = 0;
    for (const ResourcePlace &place : resources.places(ResourceType::kSound)) {
        std::shared_ptr<const Sound> sound;
        if (const Error err = readSound(resources, place.number, sound)) {
            std::printf("%s\n", err.message.c_str());
            ++damaged;
            continue;
        }
        std::printf("sound %3d", place.number);
        for (const SoundDevice device : {SoundDevice::kTandy, SoundDevice::kSpeaker}) {
            unsigned steps = 0;
            uint32_t checksum = 0;
            playThrough(sound, device, 0, [&](const std::string &line) {
                ++steps;
                checksum = crc32(reinterpret_cast<const uint8_t *>(line.data()), line.size(), checksum);
            });
            std::printf("  %s: %4u sixtieths, sent %08x", device == SoundDevice::kTandy ? "Tandy" : "speaker", steps,
                        checksum);
        }
        std::printf("\n");
    }
    std::printf("%zu sounds, %d damaged\n", resources.places(ResourceType::kSound).size(), damaged);
    return damaged ? 1 : 0;
}

int cmdSoundSent(int argc, char **argv) {
    if (argc < 4)
        return usage("sound-sent <game folder> <number> [tandy or speaker] [quieter]");
    std::shared_ptr<const Sound> sound;
    if (const Error err = openSound(argv, sound))
        return failed(argv[2], err.message);
    const uint8_t quieter = argc > 5 ? uint8_t(tool::parseNumber(argv[5])) : uint8_t(0);
    playThrough(sound, deviceNamed(argc > 4 ? argv[4] : ""), quieter,
                [](const std::string &line) { std::printf("%s\n", line.c_str()); });
    return 0;
}

int cmdSoundWav(int argc, char **argv) {
    constexpr int kRate = 48000;
    if (argc < 5)
        return usage("sound-wav <game folder> <number> <wav file> [tandy or speaker]");
    std::shared_ptr<const Sound> sound;
    if (const Error err = openSound(argv, sound))
        return failed(argv[2], err.message);
    const std::vector<uint8_t> wav =
        audio::encodePcmWav(renderSound(sound, deviceNamed(argc > 5 ? argv[5] : ""), kRate));
    std::ofstream out(argv[4], std::ios::binary);
    out.write(reinterpret_cast<const char *>(wav.data()), std::streamsize(wav.size()));
    return out ? 0 : failed(argv[4], "can't be written");
}

const tool::Commands
    kCommands("agi", {
                         {"sounds", "<game folder>",
                          "how long each sound plays, and a checksum of what is sent to play it", cmdSounds},
                         {"sound-sent", "<game folder> <number> [tandy or speaker] [quieter]",
                          "list what's sent to play a sound, a line for each sixtieth of a second", cmdSoundSent},
                         {"sound-wav", "<game folder> <number> <wav file> [tandy or speaker]",
                          "write a sound as it's heard", cmdSoundWav},
                     });

} // namespace
