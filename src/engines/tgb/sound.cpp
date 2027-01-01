// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/sound.h"

#include "audio/decode.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/tgb/script/objects.h"
#include "engines/tgb/script/values.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <limits>
#include <utility>

namespace reluva::tgb {

namespace {

// What kind of sound it is: its volume, its channel, and whether it's played over and over.
class SoundDescription : public FieldObject<Object> {
public:
    using FieldObject::FieldObject;
    static void describe(Fields &fields) {
        fields.add("volume", &SoundDescription::volume);
        fields.add("isLooping", &SoundDescription::isLooping);
        fields.add("is3D", &SoundDescription::isInSpace);
        fields.add("type", &SoundDescription::channel);
    }

    float volume = 1;
    bool isLooping = false;
    bool isInSpace = false; // which no sound of the game's is, and which does nothing here
    int channel = 0;
};

class SoundProfile : public FieldObject<Object> {
public:
    using FieldObject::FieldObject;
    static void describe(Fields &fields) {
        fields.add("filename", &SoundProfile::file);
        fields.add("preload", &SoundProfile::isPreloaded);
        const auto read = [](const Object &object, std::string_view) {
            return integerText(int32_t(static_cast<const SoundProfile &>(object).description));
        };
        const auto write = [&machine = fields.machine()](Object &object, std::string_view, const std::string &text) {
            const Object *const found = machine.objects().find(text);
            static_cast<SoundProfile &>(object).description =
                dynamic_cast<const SoundDescription *>(found) ? found->id() : 0;
        };
        fields.add("description", {read, write});
    }

    PathName file;
    bool isPreloaded = false; // before it's first played, which here is soon enough
    uint32_t description = 0;
};

} // namespace

double vorbisLength(const std::vector<uint8_t> &file) {
    constexpr char kPage[] = {'O', 'g', 'g', 'S'};
    constexpr size_t kPageHeader = 27; // the least there is of one
    constexpr size_t kPosition = 6;    // in a page's header: how many samples there are to its end
    constexpr size_t kRate = 12;       // in the first packet, which starts with its kind and "vorbis"
    constexpr char kFirst[] = {1, 'v', 'o', 'r', 'b', 'i', 's'};
    const auto first = std::search(file.begin(), file.end(), std::begin(kFirst), std::end(kFirst));
    const auto last = std::find_end(file.begin(), file.end(), std::begin(kPage), std::end(kPage));
    if (size_t(file.end() - first) < kRate + 4 || size_t(file.end() - last) < kPageHeader)
        return 0;
    MemoryReadStream in(file);
    in.seek(first - file.begin() + int64_t(kRate));
    const uint32_t rate = in.readUint32LE();
    in.seek(last - file.begin() + int64_t(kPosition));
    const uint64_t low = in.readUint32LE();
    const uint64_t samples = low | uint64_t(in.readUint32LE()) << 32;
    return rate ? double(samples) * 1000 / rate : 0;
}

// A few points of the original's curve, which is a table of 129 steps, as
// measured (sound.md, How loud): within 1.3 decibels of it from 0.05 up.
float loudness(float volume) {
    static constexpr std::pair<float, float> kPoints[] = {
        {0.0F, 0.0F},   {0.04F, 0.005F}, {0.055F, 0.011F}, {0.25F, 0.053F}, {0.5F, 0.123F},
        {0.75F, 0.25F}, {0.9F, 0.41F},   {0.93F, 0.65F},   {0.97F, 0.94F},  {1.0F, 1.0F}};
    volume = std::clamp(volume, 0.0F, 1.0F);
    size_t n = 1;
    while (volume > kPoints[n].first)
        n++;
    const auto [fromVolume, from] = kPoints[n - 1];
    const auto [toVolume, to] = kPoints[n];
    return from + (to - from) * (volume - fromVolume) / (toVolume - fromVolume);
}

SoundBoard::SoundBoard(Interface &interface, audio::Mixer *mixer) : _interface(interface), _mixer(mixer) {
    _volumes.fill(1);
    interface.addClass<SoundDescription>("AudioDescription", "SimDataBlock");
    interface.addClass<SoundProfile>("AudioProfile", "SimDataBlock");
    addFunctions(interface.machine());
}

SoundBoard::~SoundBoard() {
    stopAll();
}

void SoundBoard::addFunctions(Machine &machine) {
    const auto channelOf = [](const std::string &text) { return size_t(uint32_t(textInteger(text))); };
    machine.addFunction("OpenALInitDriver", 0, 0, [this](Machine &, const Arguments &) -> Answer {
        _isOpen = true;
        return true;
    });
    machine.addFunction("OpenALShutdownDriver", 0, 0, [this](Machine &, const Arguments &) -> Answer {
        stopAll();
        _isOpen = false;
        return {};
    });
    machine.addFunction("alGetString", 1, 1, [](Machine &, const Arguments &) -> Answer { return "Reluva"; });
    machine.addFunction("alxListenerf", 2, 2, [this](Machine &, const Arguments &a) -> Answer {
        if (fs::toLower(a[0]) == "al_gain_linear")
            _master = loudness(textNumber(a[1]));
        hear();
        return {};
    });
    machine.addFunction("alxPlay", 1, 4, [this](Machine &, const Arguments &a) -> Answer { return play(a[0]); });
    machine.addFunction("alxStop", 1, 1, [this](Machine &, const Arguments &a) -> Answer {
        stop(textInteger(a[0]));
        return {};
    });
    machine.addFunction("alxStopAll", 0, 0, [this](Machine &, const Arguments &) -> Answer {
        stopAll();
        return {};
    });
    machine.addFunction("alxIsPlaying", 1, 1,
                        [this](Machine &, const Arguments &a) -> Answer { return isPlaying(textInteger(a[0])); });
    machine.addFunction("alxSetChannelVolume", 2, 2, [this, channelOf](Machine &, const Arguments &a) -> Answer {
        const size_t channel = channelOf(a[0]);
        if (channel >= kChannels)
            return false;
        _volumes[channel] = std::clamp(textNumber(a[1]), 0.0F, 1.0F);
        hear();
        return true;
    });
    machine.addFunction("alxGetChannelVolume", 1, 1, [this, channelOf](Machine &, const Arguments &a) -> Answer {
        const size_t channel = channelOf(a[0]);
        return channel < kChannels ? _volumes[channel] : 0.0F;
    });
}

int32_t SoundBoard::play(const std::string &profile) {
    Machine &machine = _interface.machine();
    const auto *const sound = dynamic_cast<const SoundProfile *>(machine.objects().find(profile));
    const auto *const kind =
        sound ? dynamic_cast<const SoundDescription *>(machine.objects().find(sound->description)) : nullptr;
    if (!_isOpen || !kind)
        return 0;
    Voice voice;
    voice.channel = size_t(uint32_t(kind->channel));
    voice.volume = kind->volume;
    voice.loops = kind->isLooping;
    voice.file = sound->file.path;
    // Only one that's played over and over waits until it can be heard.
    if (!voice.loops && level(voice) <= 0)
        return 0;
    const std::optional<std::vector<uint8_t>> file = machine.files().read(voice.file);
    if (!file)
        return 0;
    voice.left = vorbisLength(*file);
    if (voice.left <= 0) {
        audio::Sound whole;
        if (audio::decodeSound(*file, whole) || whole.rate <= 0)
            return 0;
        voice.left = double(whole.frames()) * 1000 / whole.rate;
    }
    voice.hasStarted = level(voice) > 0;
    voice.number = ++_last;
    if (voice.loops) // told by the highest bit
        voice.number |= std::numeric_limits<int32_t>::min();
    _voices.push_back(std::move(voice));
    hear();
    return _voices.back().number;
}

void SoundBoard::stop(int32_t number) {
    std::erase_if(_voices, [&](Voice &voice) {
        if (voice.number != number)
            return false;
        silence(voice);
        return true;
    });
}

void SoundBoard::stopAll() {
    for (Voice &voice : _voices)
        silence(voice);
    _voices.clear();
}

bool SoundBoard::isPlaying(int32_t number) const {
    return std::any_of(_voices.begin(), _voices.end(),
                       [&](const Voice &voice) { return voice.number == number && voice.hasStarted; });
}

void SoundBoard::advance(uint32_t milliseconds) {
    std::erase_if(_voices, [&](Voice &voice) {
        if (!voice.loops)
            voice.left -= milliseconds;
        const bool ends = !voice.loops && voice.left <= 0;
        // One that's heard plays to its end, however the two clocks differ.
        if (ends && !(_mixer && voice.heard != audio::kNoSound && _mixer->isPlaying(voice.heard)))
            silence(voice);
        voice.hasStarted = voice.hasStarted || level(voice) > 0;
        return ends;
    });
    hear();
    // Songs are too large to keep once no one plays them.
    constexpr size_t kLargest = 2000000; // samples
    std::erase_if(_decoded, [](const auto &entry) {
        const std::shared_future<Decoded> &sound = entry.second;
        if (sound.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return false;
        const Decoded &samples = sound.get();
        return samples && samples->samples.size() > kLargest && samples.use_count() == 1;
    });
}

float SoundBoard::level(const Voice &voice) const {
    const float channel = voice.channel < kChannels ? _volumes[voice.channel] : 1.0F;
    return loudness(std::clamp(voice.volume, 0.0F, 1.0F) * channel);
}

void SoundBoard::hear() {
    if (!_mixer)
        return;
    constexpr size_t kFirstMusic = 4; // of the game's channels: 4 is the rooms' music, 5 the theme
    for (Voice &voice : _voices) {
        if (!voice.hasStarted)
            continue;
        Decoded sound;
        if (voice.heard == audio::kNoSound) {
            sound = decoded(voice.file);
            if (!sound)
                continue;
            // The game's OpenAL32.dll shares a mono sound between the two sides at equal power.
            constexpr float kShared = 0.70710678F; // the square root of 1/2
            voice.share = sound->channels == 1 ? kShared : 1.0F;
        }
        const int volume = int(level(voice) * _master * voice.share * float(audio::kMaxVolume) + 0.5F);
        if (!sound)
            _mixer->setVolume(voice.heard, volume);
        else
            voice.heard = _mixer->play(
                sound, voice.channel >= kFirstMusic ? audio::SoundType::kMusic : audio::SoundType::kEffects, volume, 0,
                voice.loops);
    }
}

SoundBoard::Decoded SoundBoard::decoded(const std::string &file) {
    auto found = _decoded.find(file);
    if (found == _decoded.end()) {
        // Away from the game, which a song would hold up for most of a second.
        std::vector<uint8_t> data = _interface.machine().files().read(file).value_or(std::vector<uint8_t>());
        found = _decoded
                    .emplace(file, std::async(std::launch::async,
                                              [data = std::move(data)] {
                                                  auto sound = std::make_shared<audio::Sound>();
                                                  if (audio::decodeSound(data, *sound))
                                                      return Decoded();
                                                  return Decoded(std::move(sound));
                                              })
                                       .share())
                    .first;
    }
    return found->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready ? found->second.get() : nullptr;
}

void SoundBoard::silence(Voice &voice) {
    if (_mixer && voice.heard != audio::kNoSound)
        _mixer->stop(voice.heard);
    voice.heard = audio::kNoSound;
}

} // namespace reluva::tgb
