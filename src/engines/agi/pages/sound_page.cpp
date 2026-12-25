// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/maths.h"
#include "engines/agi/pages/viewers.h"

#include <algorithm>
#include <array>

namespace reluva::agi {

namespace {

constexpr Color kBehind{0x10, 0x10, 0x18};
constexpr Color kOctaveLine{0x28, 0x28, 0x38};
constexpr std::array<Color, 4> kPartColours = {{{255, 120, 90}, {110, 220, 120}, {110, 160, 255}, {220, 220, 220}}};

// The lowest tone the chip has is 109 Hz; the chart is of six octaves from there.
constexpr double kLowest = 109;
constexpr int kOctaves = 6;
constexpr int kNoiseHeight = 32;
constexpr int kNoteHeight = 4;

} // namespace

SoundPage::SoundPage(const Resources &resources) : _choice(resources, ResourceType::kSound) {
}

void SoundPage::draw(Surface &screen) {
    const int bottom = screen.h - kInfoHeight;
    const int tones = bottom - kNoiseHeight;
    const int octave = tones / kOctaves;
    fill(screen, {0, 0, screen.w, bottom}, kBehind);
    for (int i = 0; i <= kOctaves; ++i)
        fill(screen, {0, tones - i * octave, screen.w, tones - i * octave + 1}, kOctaveLine);
    std::span<const uint8_t> data;
    Sound sound;
    Error err = _choice.find(data);
    if (!err)
        err = parseSound(data, sound);
    if (err) {
        drawInfo(screen, _choice.text(), err.message);
        return;
    }
    const uint32_t duration = std::max(sound.duration(), uint32_t(1));
    std::string notes;
    for (size_t part = 0; part < sound.parts.size(); ++part) {
        uint32_t at = 0;
        for (const Note &note : sound.parts[part]) {
            const int left = int(uint64_t(at) * uint64_t(screen.w) / duration);
            at += note.duration;
            // Notes of the same pitch are told apart by the pixel between them.
            const int right = std::max(left + 1, int(uint64_t(at) * uint64_t(screen.w) / duration) - 1);
            const double hertz = note.frequency();
            if (note.attenuation == kSilent || (part != kNoisePart && hertz <= 0))
                continue;
            const int height = part == kNoisePart ? (note.pitch + 1) * 3 : kNoteHeight;
            const int foot = part == kNoisePart ? bottom - 2 : tones - int(maths::log2(hertz / kLowest) * octave);
            const Color full = kPartColours[part];
            const int light = kSilent - note.attenuation + 3;
            const auto dim = [light](uint8_t value) { return uint8_t(value * light / (kSilent + 3)); };
            fill(screen, {left, foot - height, right, foot}, {dim(full.r), dim(full.g), dim(full.b)});
        }
        notes += (part ? ", " : "") + std::to_string(sound.parts[part].size());
    }
    const uint32_t tenths = duration * 10 / kSoundTicksPerSecond;
    drawInfo(screen, _choice.text() + ", " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " s",
             "notes: " + notes + " (red, green, blue; the noise at the foot)   Tab: next page");
}

bool SoundPage::handleKey(uint32_t key) {
    return _choice.handleKey(key);
}

} // namespace reluva::agi
