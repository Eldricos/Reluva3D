// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: the game's sounds in their three forms, built here
// as docs/engines/odyssey/games/kotor/formats/sounds.md lays them out.

#include "audio/decode.h"
#include "common/bytes.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/game/area_sounds.h"

#include "tests/common/data/tone440_mp3.h"
#include "tests/support/test.h"

#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

void append(Bytes &b, std::string_view s) {
    b.insert(b.end(), s.begin(), s.end());
}

void append32(Bytes &b, uint32_t v) {
    uint8_t x[4];
    writeLE32(x, v);
    b.insert(b.end(), x, x + 4);
}

// A RIFF WAVE of 16-bit mono PCM at 22,050 Hz, its 4 samples 1 to 4.
Bytes pcm() {
    Bytes b;
    append(b, "RIFF");
    append32(b, 36 + 8);
    append(b, "WAVEfmt ");
    append32(b, 16);
    const uint8_t format[16] = {1, 0, 1, 0, 0x22, 0x56, 0, 0, 0x44, 0xac, 0, 0, 2, 0, 16, 0};
    b.insert(b.end(), format, format + 16);
    append(b, "data");
    append32(b, 8);
    for (const uint8_t v : {1, 0, 2, 0, 3, 0, 4, 0})
        b.push_back(v);
    return b;
}

// The voices' 58 bytes: a header that claims no sound (sounds.md).
Bytes emptyHeader() {
    Bytes b;
    append(b, "RIFF");
    append32(b, 50);
    append(b, "WAVEfmt ");
    append32(b, 18);
    const uint8_t format[18] = {1, 0, 1, 0, 0x22, 0x56, 0, 0, 0x22, 0x56, 0, 0, 1, 0, 8, 0, 0, 0};
    b.insert(b.end(), format, format + 18);
    append(b, "fact");
    append32(b, 4);
    append32(b, 0);
    append(b, "data");
    append32(b, 0);
    return b;
}

void testForms() {
    const Bytes tone(std::begin(kTone440Mp3), std::end(kTone440Mp3));
    audio::Sound direct;
    CHECK(!audio::decodeSound(tone, direct));
    size_t start = 99;
    // A plain WAV.
    CHECK(soundWrapping(pcm(), start) == SoundWrapping::kPlain && start == 0);
    audio::Sound s;
    CHECK(!decodeGameSound(pcm(), s) && s.rate == 22050 && s.samples.size() == 4 && s.samples[3] == 4);
    // The voices' form: the empty header, then the MP3 decoded as if alone.
    Bytes voice = emptyHeader();
    CHECK(voice.size() == 58);
    voice.insert(voice.end(), tone.begin(), tone.end());
    CHECK(soundWrapping(voice, start) == SoundWrapping::kEmptyHeader && start == 58);
    CHECK(!decodeGameSound(voice, s) && s.samples == direct.samples && s.rate == direct.rate);
    // streamsounds/' form: 470 bytes of MPEG frames, then a whole WAV.
    Bytes cry(470, 0x55);
    cry[0] = 0xff;
    cry[1] = 0xf3;
    const Bytes wav = pcm();
    cry.insert(cry.end(), wav.begin(), wav.end());
    CHECK(soundWrapping(cry, start) == SoundWrapping::kMP3Before && start == 470);
    CHECK(!decodeGameSound(cry, s) && s.samples.size() == 4 && s.samples[0] == 1);
    // The empty header alone isn't wrapping anything; MPEG frames with no
    // WAV after them are an MP3.
    CHECK(soundWrapping(emptyHeader(), start) == SoundWrapping::kPlain && start == 0);
    CHECK(soundWrapping(tone, start) == SoundWrapping::kPlain);
    CHECK(!decodeGameSound(tone, s) && s.samples == direct.samples);
}

// A GIT's area properties and one placed sound, its UTS as the steam
// loops' and ship attacks' are, and how loud a sound is by distance.
void testAreaSounds() {
    using namespace reluva::odyssey;
    GFF git("GIT ");
    GFFStruct &props = git.root().addStruct("AreaProperties", 100);
    props.addInt("MusicDay", 2);
    props.addInt("AmbientSndDay", 32);
    props.addInt("AmbientSndDayVol", 86);
    props.addInt("MusicDelay", 5000);
    for (const char *name : {"steam", "missing"}) {
        GFFStruct &e = git.root().addList("SoundList").emplace_back(6);
        e.addResRef("TemplateResRef", name);
        e.addFloat("XPosition", 1);
        e.addFloat("YPosition", 2);
        e.addFloat("ZPosition", 3);
    }
    GFF uts("UTS ");
    GFFStruct &u = uts.root();
    u.addString("Tag", "s");
    u.addByte("Looping", 1);
    u.addByte("RandomPosition", 1);
    u.addFloat("MinDistance", 2);
    u.addFloat("MaxDistance", 20);
    u.addFloat("RandomRangeX", 10);
    u.addDword("Interval", 15000);
    u.addDword("IntervalVrtn", 5000);
    u.addByte("Volume", 72);
    std::vector<GFFStruct> &list = u.addList("Sounds");
    list.emplace_back(0).addResRef("Sound", "pl_steamloop");
    list.emplace_back(0).addResRef("Sound", "");

    const AreaAudio a = readAreaAudio(git);
    CHECK(a.musicDay == 2 && a.ambientDay == 32 && a.ambientDayVolume == 86 && a.musicDelay == 5000);
    const std::vector<PlacedSound> placed = readSounds(git, [&](const std::string &resref, uint16_t, GFF &out) {
        out = uts;
        return resref == "steam";
    });
    CHECK(placed.size() == 1);
    const PlacedSound &p = placed[0];
    CHECK(p.tag == "s" && p.position[0] == 1 && p.position[2] == 3 && p.active && p.looping && !p.continuous);
    CHECK(p.positional && p.randomPosition && !p.random && p.rangeX == 10 && p.rangeY == 0);
    CHECK(p.interval == 15000 && p.intervalVariation == 5000 && p.volume == 72);
    CHECK(p.sounds == std::vector<std::string>{"pl_steamloop"});

    CHECK(loudness(p, 1) == 1 && loudness(p, 2) == 1 && loudness(p, 11) == 0.5f && loudness(p, 20) == 0);
    PlacedSound everywhere = p;
    everywhere.positional = false;
    CHECK(loudness(everywhere, 100) == 1);
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.sounds",
                                        {
                                            {"sound forms", [](const std::filesystem::path &) { testForms(); }},
                                            {"area sounds", [](const std::filesystem::path &) { testAreaSounds(); }},
                                        });
