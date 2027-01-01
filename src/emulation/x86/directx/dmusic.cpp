// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/dmusic.h"

#include "audio/general_midi.h"

#include "emulation/x86/directx/dmusic_state.h"
#include "emulation/x86/sound_lines.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace reluva::x86 {

namespace dmusic {

namespace {

const char *const kIidUnknown = "{00000000-0000-0000-c000-000000000046}";
const char *const kIidPersist = "{0000010c-0000-0000-c000-000000000046}";
// The second versions, which the DirectX 7 manual doesn't describe: taken
// as the first ones' under another identifier.
const char *const kIidMusic2 = "{6fc2cae1-bc78-11d2-afa6-00aa0024d8b6}";
const char *const kIidPerformance2 = "{6fc2cae0-bc78-11d2-afa6-00aa0024d8b6}";
const char *const kIidSegment2 = "{d38894d1-c052-11d2-872f-00600893b1bd}";

ComInterface make(const char *name, const char *iid, std::vector<ComInterface::Method> methods) {
    static const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
    methods.insert(methods.begin(), kUnknown.begin(), kUnknown.end());
    return {name, iid, std::move(methods), 0};
}

const ComInterface *match(const std::string &iid, const ComInterface &iface) {
    return iid == iface.iid || iid == kIidUnknown ? &iface : nullptr;
}

} // namespace

Interfaces::Interfaces()
    : music(make("IDirectMusic", "{6536115a-7b2d-11d2-ba18-0000f875ac12}",
                 {{"EnumPort", 2},
                  {"CreateMusicBuffer", 3},
                  {"CreatePort", 4},
                  {"EnumMasterClock", 2},
                  {"GetMasterClock", 2},
                  {"SetMasterClock", 1},
                  {"Activate", 1},
                  {"GetDefaultPort", 1},
                  {"SetDirectSound", 2}})),
      buffer(make("IDirectMusicBuffer", "{d2ac2878-b39b-11d1-8704-00600893b1bd}",
                  {{"Flush", 0},
                   {"TotalTime", 1},
                   {"PackStructured", 4},
                   {"PackUnstructured", 5},
                   {"ResetReadPtr", 0},
                   {"GetNextEvent", 4},
                   {"GetRawBufferPtr", 1},
                   {"GetStartTime", 1},
                   {"GetUsedBytes", 1},
                   {"GetMaxBytes", 1},
                   {"GetBufferFormat", 1},
                   {"SetStartTime", 2},
                   {"SetUsedBytes", 1}})),
      port(make("IDirectMusicPort", "{08f2d8c9-37c2-11d2-b9f9-0000f875ac12}",
                {{"PlayBuffer", 1},
                 {"SetReadNotificationHandle", 1},
                 {"Read", 1},
                 {"DownloadInstrument", 4},
                 {"UnloadInstrument", 1},
                 {"GetLatencyClock", 1},
                 {"GetRunningStats", 1},
                 {"Compact", 0},
                 {"GetCaps", 1},
                 {"DeviceIoControl", 7},
                 {"SetNumChannelGroups", 1},
                 {"GetNumChannelGroups", 1},
                 {"Activate", 1},
                 {"SetChannelPriority", 3},
                 {"GetChannelPriority", 3},
                 {"SetDirectSound", 2},
                 {"GetFormat", 3}})),
      clock(make("IReferenceClock", "{56a86897-0ad4-11ce-b03a-0020af0ba770}",
                 {{"GetTime", 1}, {"AdviseTime", 6}, {"AdvisePeriodic", 6}, {"Unadvise", 1}})),
      collection(make("IDirectMusicCollection", "{d2ac287c-b39b-11d1-8704-00600893b1bd}",
                      {{"GetInstrument", 2}, {"EnumInstrument", 4}})),
      instrument(
          make("IDirectMusicInstrument", "{d2ac287d-b39b-11d1-8704-00600893b1bd}", {{"GetPatch", 1}, {"SetPatch", 1}})),
      downloaded(make("IDirectMusicDownloadedInstrument", "{d2ac287e-b39b-11d1-8704-00600893b1bd}", {})),
      band(make("IDirectMusicBand", "{d2ac28c0-b39b-11d1-8704-00600893b1bd}",
                {{"CreateSegment", 1}, {"Download", 1}, {"Unload", 1}})),
      object(make("IDirectMusicObject", "{d2ac28b5-b39b-11d1-8704-00600893b1bd}",
                  {{"GetDescriptor", 1}, {"SetDescriptor", 1}, {"ParseDescriptor", 2}})),
      persist(make("IPersistStream", "{00000109-0000-0000-c000-000000000046}",
                   {{"GetClassID", 1}, {"IsDirty", 0}, {"Load", 1}, {"Save", 2}, {"GetSizeMax", 1}})),
      loader(make("IDirectMusicLoader", "{2ffaaca2-5dca-11d2-afa6-00aa0024d8b6}",
                  {{"GetObject", 3},
                   {"SetObject", 1},
                   {"SetSearchDirectory", 3},
                   {"ScanDirectory", 3},
                   {"CacheObject", 1},
                   {"ReleaseObject", 1},
                   {"ClearCache", 1},
                   {"EnableCache", 2},
                   {"EnumObject", 3}})),
      getLoader(make("IDirectMusicGetLoader", "{68a04844-d13d-11d1-afa6-00aa0024d8b6}", {{"GetLoader", 1}})),
      segment(make("IDirectMusicSegment", "{f96029a2-4282-11d2-8717-00600893b1bd}",
                   {{"GetLength", 1},
                    {"SetLength", 1},
                    {"GetRepeats", 1},
                    {"SetRepeats", 1},
                    {"GetDefaultResolution", 1},
                    {"SetDefaultResolution", 1},
                    {"GetTrack", 4},
                    {"GetTrackGroup", 2},
                    {"InsertTrack", 2},
                    {"RemoveTrack", 1},
                    {"InitPlay", 3},
                    {"GetGraph", 1},
                    {"SetGraph", 1},
                    {"AddNotificationType", 1},
                    {"RemoveNotificationType", 1},
                    {"GetParam", 6},
                    {"SetParam", 5},
                    {"Clone", 3},
                    {"SetStartPoint", 1},
                    {"GetStartPoint", 1},
                    {"SetLoopPoints", 2},
                    {"GetLoopPoints", 2},
                    {"SetPChannelsUsed", 2}})),
      segmentState(
          make("IDirectMusicSegmentState", "{a3afdcc7-d3ee-11d1-bc8d-00a0c922e6eb}",
               {{"GetRepeats", 1}, {"GetSegment", 1}, {"GetStartTime", 1}, {"GetSeek", 1}, {"GetStartPoint", 1}})),
      performance(make("IDirectMusicPerformance", "{07d43d03-6523-11d2-871d-00600893b1bd}",
                       {{"Init", 3},
                        {"PlaySegment", 5}, // the start time is two words
                        {"Stop", 4},
                        {"GetSegmentState", 2},
                        {"SetPrepareTime", 1},
                        {"GetPrepareTime", 1},
                        {"SetBumperLength", 1},
                        {"GetBumperLength", 1},
                        {"SendPMsg", 1},
                        {"MusicToReferenceTime", 2},
                        {"ReferenceToMusicTime", 3},
                        {"IsPlaying", 2},
                        {"GetTime", 2},
                        {"AllocPMsg", 2},
                        {"FreePMsg", 1},
                        {"GetGraph", 1},
                        {"SetGraph", 1},
                        {"SetNotificationHandle", 3},
                        {"GetNotificationPMsg", 1},
                        {"AddNotificationType", 1},
                        {"RemoveNotificationType", 1},
                        {"AddPort", 1},
                        {"RemovePort", 1},
                        {"AssignPChannelBlock", 3},
                        {"AssignPChannel", 4},
                        {"PChannelInfo", 4},
                        {"DownloadInstrument", 8},
                        {"Invalidate", 2},
                        {"GetParam", 6},
                        {"SetParam", 5},
                        {"GetGlobalParam", 3},
                        {"SetGlobalParam", 3},
                        {"GetLatencyTime", 1},
                        {"GetQueueTime", 1},
                        {"AdjustTime", 2},
                        {"CloseDown", 0},
                        {"GetResolvedTime", 4},
                        {"MIDIToMusic", 5},
                        {"MusicToMIDI", 5},
                        {"TimeToRhythm", 6},
                        {"RhythmToTime", 6}})),
      graph(make("IDirectMusicGraph", "{2befc277-5497-11d2-bccb-00a0c922e6eb}",
                 {{"StampPMsg", 1}, {"InsertTool", 4}, {"GetTool", 2}, {"RemoveTool", 1}})),
      style(make("IDirectMusicStyle", "{d2ac28bd-b39b-11d1-8704-00600893b1bd}",
                 {{"GetBand", 2},
                  {"EnumBand", 2},
                  {"GetDefaultBand", 1},
                  {"EnumMotif", 2},
                  {"GetMotif", 2},
                  {"GetDefaultChordMap", 1},
                  {"EnumChordMap", 2},
                  {"GetChordMap", 2},
                  {"GetTimeSignature", 1},
                  {"GetEmbellishmentLength", 4},
                  {"GetTempo", 1}})),
      chordMap(make("IDirectMusicChordMap", "{d2ac28be-b39b-11d1-8704-00600893b1bd}", {{"GetScale", 1}})),
      composer(make("IDirectMusicComposer", "{d2ac28bf-b39b-11d1-8704-00600893b1bd}",
                    {{"ComposeSegmentFromTemplate", 5},
                     {"ComposeSegmentFromShape", 8},
                     {"ComposeTransition", 7},
                     {"AutoTransition", 8},
                     {"ComposeTemplateFromShape", 6},
                     {"ChangeChordMap", 3}})),
      track(make("IDirectMusicTrack", "{f96029a1-4282-11d2-8717-00600893b1bd}",
                 {{"Init", 1},
                  {"InitPlay", 5},
                  {"EndPlay", 1},
                  {"Play", 8},
                  {"GetParam", 4},
                  {"SetParam", 3},
                  {"IsParamSupported", 1},
                  {"AddNotificationType", 1},
                  {"RemoveNotificationType", 1},
                  {"Clone", 3}})) {
}

// --- which interfaces each object has ---

const ComInterface *Loadable::query(const std::string &iid) {
    const std::array<const ComInterface *, 3> all = {&own(), &_s->in.object, &_s->in.persist};
    for (const ComInterface *each : all)
        if (const ComInterface *found = match(iid, *each))
            return found;
    return iid == kIidPersist ? &_s->in.persist : nullptr;
}

const ComInterface *Segment::query(const std::string &iid) {
    if (iid == kIidSegment2)
        return &_s->in.segment;
    return iid == _s->in.graph.iid ? &_s->in.graph : Loadable::query(iid);
}

const ComInterface *Instrument::query(const std::string &iid) {
    return match(iid, _s->in.instrument);
}

const ComInterface *DownloadedInstrument::query(const std::string &iid) {
    return match(iid, _s->in.downloaded);
}

const ComInterface *Graph::query(const std::string &iid) {
    return match(iid, _s->in.graph);
}

const ComInterface *Track::query(const std::string &iid) {
    return match(iid, _s->in.track);
}

const ComInterface *SegmentState::query(const std::string &iid) {
    return match(iid, _s->in.segmentState);
}

const ComInterface *Loader::query(const std::string &iid) {
    const ComInterface *found = match(iid, _s->in.loader);
    return found ? found : match(iid, _s->in.getLoader);
}

const ComInterface *Composer::query(const std::string &iid) {
    return match(iid, _s->in.composer);
}

const ComInterface *Clock::query(const std::string &iid) {
    return match(iid, _s->in.clock);
}

const ComInterface *MusicBuffer::query(const std::string &iid) {
    return match(iid, _s->in.buffer);
}

const ComInterface *Port::query(const std::string &iid) {
    return match(iid, _s->in.port);
}

const ComInterface *Music::query(const std::string &iid) {
    return iid == kIidMusic2 ? &_s->in.music : match(iid, _s->in.music);
}

const ComInterface *Performance::query(const std::string &iid) {
    if (iid == kIidPerformance2)
        return &_s->in.performance;
    const ComInterface *found = match(iid, _s->in.performance);
    return found ? found : match(iid, _s->in.graph);
}

} // namespace dmusic

using namespace dmusic;

DirectMusic::State::State(Win32Process &p, audio::Mixer &m, std::shared_ptr<const audio::MidiInstruments> i,
                          std::shared_ptr<SoundLines> l)
    : process(p), cpu(p.cpu()), mixer(m), instruments(std::move(i)), lines(std::move(l)), com(p) {
    // DirectMusic plays the game's own DLS instruments with General MIDI's
    // under them, which a port can't: its music stays on Reluva's set.
    if (instruments && instruments->port())
        instruments = audio::generalMidi();
    for (ComInterface *each :
         {&in.music,       &in.buffer, &in.port,    &in.clock,    &in.collection, &in.instrument, &in.downloaded,
          &in.band,        &in.object, &in.persist, &in.loader,   &in.getLoader,  &in.segment,    &in.segmentState,
          &in.performance, &in.graph,  &in.style,   &in.chordMap, &in.composer,   &in.track})
        com.define(*each);
    process.comInterfaces.emplace_back("IDirectMusic2", kIidMusic2);
    process.comInterfaces.emplace_back("IDirectMusicPerformance2", kIidPerformance2);
    process.comInterfaces.emplace_back("IDirectMusicSegment2", kIidSegment2);
}

int64_t DirectMusic::State::now() const {
    return process.milliseconds ? int64_t(process.milliseconds()) * 10000 : 0;
}

uint32_t DirectMusic::State::give(const std::shared_ptr<ComObject> &object, const ComInterface &iface) {
    ++object->refs;
    return com.pointer(object, iface);
}

uint32_t DirectMusic::State::give(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface) {
    if (!out || !cpu.valid(out, 4))
        return kEPointer;
    cpu.write32(out, give(object, iface));
    return kSOk;
}

std::shared_ptr<ComObject> DirectMusic::State::make(const std::string &clsid) {
    if (clsid == kClsidDirectMusic)
        return std::make_shared<Music>(this);
    if (clsid == kClsidPerformance) {
        auto made = std::make_shared<Performance>(this);
        performances.erase(
            std::remove_if(performances.begin(), performances.end(), [](const auto &w) { return w.expired(); }),
            performances.end());
        performances.push_back(made);
        return made;
    }
    if (clsid == kClsidLoader)
        return std::make_shared<Loader>(this);
    if (clsid == kClsidSegment)
        return std::make_shared<Segment>(this);
    if (clsid == kClsidStyle)
        return std::make_shared<Style>(this);
    if (clsid == kClsidBand)
        return std::make_shared<Band>(this);
    if (clsid == kClsidCollection)
        return std::make_shared<Collection>(this);
    if (clsid == kClsidChordMap)
        return std::make_shared<ChordMap>(this);
    if (clsid == kClsidComposer)
        return std::make_shared<Composer>(this);
    if (clsid == kClsidGraph)
        return std::make_shared<Graph>(this);
    if (clsid == kClsidSegmentState)
        return std::make_shared<SegmentState>(this);
    if (isTrack(clsid))
        return std::make_shared<Track>(this, clsid);
    return nullptr;
}

uint32_t DirectMusic::State::callMethod(uint32_t pointer, uint32_t index, std::vector<uint32_t> args) const {
    if (isEnding)
        return kEFail;
    if (!cpu.valid(pointer, 4) || !cpu.valid(cpu.read32(pointer), 4 * index + 4))
        return kEPointer;
    args.insert(args.begin(), pointer);
    uint32_t result = kEFail;
    if (Error error = cpu.call(cpu.read32(cpu.read32(pointer) + 4 * index), args, result))
        cpu.abort(error.message);
    return result;
}

uint32_t DirectMusic::State::queryInterface(uint32_t pointer, const std::string &iid) const {
    const uint32_t memory = process.memory().alloc(20);
    if (!memory)
        return 0;
    ComHost::writeGuid(cpu, memory, iid);
    cpu.write32(memory + 16, 0);
    const uint32_t result = callMethod(pointer, 0, {memory, memory + 16});
    const uint32_t found = result == kSOk ? cpu.read32(memory + 16) : 0;
    process.memory().free(memory);
    return found;
}

std::vector<uint8_t> DirectMusic::State::readStream(uint32_t stream) const {
    constexpr uint32_t kRead = 3; // ISequentialStream's
    constexpr uint32_t kPiece = 0x10000;
    std::vector<uint8_t> out;
    const uint32_t memory = process.memory().alloc(kPiece + 4);
    if (!memory)
        return out;
    size_t wanted = 8; // a RIFF form's header, which tells the rest
    while (out.size() < wanted) {
        const uint32_t piece = uint32_t(std::min<size_t>(kPiece, wanted - out.size()));
        cpu.write32(memory + kPiece, 0);
        const uint32_t result = callMethod(stream, kRead, {memory, piece, memory + kPiece});
        const uint32_t got = std::min(cpu.read32(memory + kPiece), piece);
        if (result >= 0x80000000u || !got)
            break;
        out.insert(out.end(), cpu.memory().data() + memory, cpu.memory().data() + memory + got);
        if (out.size() == 8 && wanted == 8) {
            wanted = SIZE_MAX;
            if (!std::memcmp(out.data(), "RIFF", 4)) {
                const uint32_t size = cpu.read32(memory + got - 4);
                wanted = 8 + size_t(size) + (size & 1);
            }
        }
    }
    process.memory().free(memory);
    return out;
}

std::optional<std::vector<uint8_t>> DirectMusic::State::readFile(const std::string &windowsPath) const {
    const uint32_t handle = process.openFile(windowsPath, "rb");
    if (!handle)
        return std::nullopt;
    std::vector<uint8_t> out;
    uint8_t piece[4096];
    for (size_t n; (n = std::fread(piece, 1, sizeof piece, process.file(handle)->file)) > 0;)
        out.insert(out.end(), piece, piece + n);
    process.closeFile(handle);
    return out;
}

DirectMusic::DirectMusic(Win32Process &process, audio::Mixer &mixer,
                         std::shared_ptr<const audio::MidiInstruments> instruments, std::shared_ptr<SoundLines> lines)
    : _s(std::make_shared<State>(process, mixer, std::move(instruments), orOwnLines(std::move(lines)))) {
    const std::weak_ptr<State> weak = _s;
    _s->lines->onChange([weak](SoundLines::Line, bool) {
        if (const auto s = weak.lock())
            for (const Output *output : s->outputs)
                output->applyVolume();
    });
    process.addEventSource([weak] {
        const auto s = weak.lock();
        if (!s)
            return;
        for (const auto &each : s->performances)
            if (const auto performance = each.lock())
                performance->takeNotices();
    });
    auto earlier = process.createComObject;
    process.createComObject = [weak, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        const auto s = weak.lock();
        const std::shared_ptr<ComObject> made = s ? s->make(clsid) : nullptr;
        if (!made)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        const ComInterface *iface = made->query(iid);
        return iface ? s->give(out, made, *iface) : kENoInterface;
    };
}

DirectMusic::~DirectMusic() {
    _s->isEnding = true;
}

} // namespace reluva::x86
