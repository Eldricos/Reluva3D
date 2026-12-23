// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/directmusic.h"

#include "common/riff.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace reluva::audio {

namespace {

// DMUS_PLAYMODE flags.
enum : int { kKeyRoot = 1, kChordRoot = 2, kScaleIntervals = 4, kChordIntervals = 8, kPartsMode = 16 };
// DMUS_COMMANDT types.
enum : int { kGroove = 0, kCommandFill = 1, kCommandIntro = 2, kCommandBreak = 3, kCommandEnd = 4, kEndAndIntro = 5 };
// Curve types and shapes as the game's files use them
// (docs/common/audio/directmusic.md).
enum : int { kCurvePitchBend = 3, kCurveController = 4 };
enum : int { kShapeLinear = 0, kShapeInstant = 1, kShapeExp = 2, kShapeLog = 3, kShapeSine = 4 };

constexpr int kCurveStep = 24;  // ticks between a curve's steps (a 32nd note)
constexpr double kSlack = 1e-6; // ticks, for sums that ought to be equal
constexpr double kNever = std::numeric_limits<double>::infinity();
constexpr int kResetControllers = 121;
constexpr float kMasterGain = 0.35f; // the synthesizer's whole mix, so a busy band stays under full scale

// A record array chunk: a DWORD record size, then the records.
template<class F>
void records(const RiffChunk &c, size_t smallest, F each) {
    const size_t size = c.u32(0);
    if (size < smallest)
        return;
    for (size_t at = 4; at + size <= c.size; at += size)
        each(at, size);
}

DmTimeSig timeSig(const RiffChunk &c, size_t at) {
    DmTimeSig t;
    t.beatsPerMeasure = std::max(1, int(c.u8(at)));
    t.beat = c.u8(at + 1);
    t.gridsPerBeat = std::max(1, int(c.u16(at + 2)));
    return t;
}

std::string unfoName(const RiffChunk &c) {
    if (const RiffChunk *unfo = c.findList("UNFO"))
        if (const RiffChunk *unam = unfo->find("UNAM"))
            return unam->text16();
    return {};
}

DmReference reference(const RiffChunk &dmrf) {
    DmReference r;
    if (const RiffChunk *guid = dmrf.find("guid"); guid && guid->size >= 16) {
        r.guid.emplace();
        std::copy_n(guid->data, 16, r.guid->begin());
    }
    if (const RiffChunk *name = dmrf.find("name"))
        r.name = name->text16();
    if (const RiffChunk *file = dmrf.find("file"))
        r.file = file->text16();
    return r;
}

// A patch's bank as DlsInstrument has it.
uint32_t bankOf(uint32_t patch) {
    return (patch >> 16 & 0x7f) << 8 | (patch >> 8 & 0x7f) | (patch & DlsInstrument::kDrums);
}
// General MIDI's tenth channel is the drums' whether the patch says so or not.
uint32_t generalBankOf(uint32_t patch, int channel) {
    return bankOf(patch) | (channel % 16 == 9 ? DlsInstrument::kDrums : 0);
}

void readBandForm(const RiffChunk &form, DmBand &out) {
    out.name = unfoName(form);
    const RiffChunk *lbil = form.findList("lbil");
    if (!lbil)
        return;
    for (const RiffChunk *lbin : lbil->lists("lbin")) {
        const RiffChunk *bins = lbin->find("bins");
        if (!bins || bins->size < 36)
            continue;
        DmInstrument i;
        i.patch = bins->u32(0);
        i.channel = int(bins->u32(24));
        i.flags = bins->u32(28);
        i.pan = bins->u8(32);
        i.volume = bins->u8(33);
        i.transpose = bins->s16(34);
        if (const RiffChunk *dmrf = lbin->findList("DMRF"))
            i.dls = reference(*dmrf);
        out.instruments.push_back(i);
    }
}

// Microsoft's StoredRangeToActualRange: a stored randomisation range
// (0-255) in ticks.
int actualRange(int stored) {
    if (stored <= 190)
        return stored;
    if (stored <= 212)
        return (stored - 190) * 5 + 190;
    if (stored <= 232)
        return (stored - 212) * 10 + 300;
    return (stored - 232) * 50 + 500;
}

float curveShape(int shape, float x) {
    switch (shape) {
    case kShapeInstant:
        return 1;
    case kShapeExp:
        return x * x;
    case kShapeLog:
        return std::sqrt(x);
    case kShapeSine:
        return 0.5f - 0.5f * std::cos(3.14159265f * x);
    default:
        return x;
    }
}

} // namespace

int DmTimeSig::gridTicks(int grid) const {
    const int b = beatTicks();
    return (grid / gridsPerBeat) * b + (grid % gridsPerBeat) * (b / gridsPerBeat);
}

std::vector<int> DmPart::variations() const {
    std::vector<int> out;
    for (int v = 0; v < 32; ++v)
        if (variationChoices[size_t(v)] & 0x1fffffff)
            out.push_back(v);
    return out;
}

Error readDmBand(const std::vector<uint8_t> &data, DmBand &out) {
    out = DmBand{};
    RiffChunk top;
    if (Error err = readRiff(data, top))
        return err;
    if (top.type != "DMBD")
        return Error::fail("not a DirectMusic band");
    readBandForm(top, out);
    return Error::success();
}

Error readDmStyle(const std::vector<uint8_t> &data, DmStyle &out) {
    out = DmStyle{};
    RiffChunk top;
    if (Error err = readRiff(data, top))
        return err;
    if (top.type != "DMST")
        return Error::fail("not a DirectMusic style");
    out.name = unfoName(top);
    if (const RiffChunk *styh = top.find("styh"); styh && styh->size >= 12) {
        out.timeSig = timeSig(*styh, 0);
        double tempo = 0;
        std::memcpy(&tempo, styh->data + styh->size - 8, 8); // after the time signature, packed or not
        if (tempo > 1 && tempo < 1000)
            out.tempo = tempo;
    }
    std::map<std::array<uint8_t, 16>, size_t> partOf;
    for (const RiffChunk *list : top.lists("part")) {
        const RiffChunk *prth = list->find("prth");
        if (!prth || prth->size < 151)
            continue;
        DmPart p;
        p.timeSig = timeSig(*prth, 0);
        for (size_t v = 0; v < 32; ++v)
            p.variationChoices[v] = prth->u32(4 + 4 * v);
        std::memcpy(p.guid.data(), prth->data + 132, 16);
        p.measures = std::max(1, int(prth->u16(148)));
        p.playMode = prth->u8(150);
        if (const RiffChunk *note = list->find("note"))
            records(*note, 22, [&](size_t at, size_t) {
                DmNote n;
                n.grid = note->s32(at);
                n.variations = note->u32(at + 4);
                n.duration = note->s32(at + 8);
                n.offset = note->s16(at + 12);
                n.musicValue = note->u16(at + 14);
                n.velocity = note->u8(at + 16);
                n.timeRange = note->u8(at + 17);
                n.durationRange = note->u8(at + 18);
                n.velocityRange = note->u8(at + 19);
                n.playMode = note->u8(at + 21);
                p.notes.push_back(n);
            });
        if (const RiffChunk *crve = list->find("crve"))
            records(*crve, 28, [&](size_t at, size_t) {
                DmCurve c;
                c.grid = crve->s32(at);
                c.variations = crve->u32(at + 4);
                c.duration = crve->s32(at + 8);
                c.offset = crve->s16(at + 16);
                c.startValue = crve->s16(at + 18);
                c.endValue = crve->s16(at + 20);
                c.type = crve->u8(at + 24);
                c.shape = crve->u8(at + 25);
                c.cc = crve->u8(at + 26);
                p.curves.push_back(c);
            });
        partOf[p.guid] = out.parts.size();
        out.parts.push_back(std::move(p));
    }
    for (const RiffChunk *list : top.lists("pttn")) {
        const RiffChunk *ptnh = list->find("ptnh");
        if (!ptnh || ptnh->size < 10)
            continue;
        DmPattern p;
        p.name = unfoName(*list);
        p.timeSig = timeSig(*ptnh, 0);
        p.grooveBottom = ptnh->u8(4);
        p.grooveTop = ptnh->u8(5);
        p.embellishment = ptnh->u16(6);
        p.measures = std::max(1, int(ptnh->u16(8)));
        if (const RiffChunk *mtfs = list->find("mtfs")) {
            p.repeats = mtfs->s32(0);
            p.playStart = mtfs->s32(4);
            p.loopStart = mtfs->s32(8);
            p.loopEnd = mtfs->s32(12);
            p.resolution = mtfs->u32(16);
        }
        for (const RiffChunk *pref : list->lists("pref")) {
            const RiffChunk *prfc = pref->find("prfc");
            if (!prfc || prfc->size < 22)
                continue;
            std::array<uint8_t, 16> guid;
            std::memcpy(guid.data(), prfc->data, 16);
            const auto part = partOf.find(guid);
            if (part == partOf.end())
                continue;
            DmPartRef r;
            r.part = part->second;
            // DirectX 7's 22 bytes give the channel as the logical part;
            // later ones add a performance channel.
            r.channel = prfc->size >= 28 ? int(prfc->u32(24)) : prfc->u16(16);
            r.lockId = prfc->u8(18);
            r.subChordLevel = prfc->u8(19);
            r.randomVariation = prfc->u8(21);
            r.variations = out.parts[r.part].variations();
            p.parts.push_back(r);
        }
        out.patterns.push_back(std::move(p));
    }
    for (const RiffChunk *list : top.lists("prrf"))
        for (const RiffChunk *dmrf : list->lists("DMRF"))
            out.chordMaps.push_back(reference(*dmrf));
    for (const RiffChunk &c : top.children)
        if (c.id == "RIFF" && c.type == "DMBD") {
            DmBand b;
            readBandForm(c, b);
            out.bands.push_back(std::move(b));
        }
    return Error::success();
}

Error readDmSegment(const std::vector<uint8_t> &data, DmSegment &out) {
    out = DmSegment{};
    RiffChunk top;
    if (Error err = readRiff(data, top))
        return err;
    if (top.type != "DMSG")
        return Error::fail("not a DirectMusic segment");
    out.name = unfoName(top);
    if (const RiffChunk *segh = top.find("segh"); segh && segh->size >= 20) {
        out.repeats = int(segh->u32(0));
        out.length = segh->s32(4);
        out.playStart = segh->s32(8);
        out.loopStart = segh->s32(12);
        out.loopEnd = segh->s32(16);
        out.resolution = segh->u32(20);
    }
    const RiffChunk *trkl = top.findList("trkl");
    if (!trkl)
        return Error::fail("no tracks");
    for (const RiffChunk &track : trkl->children) {
        if (track.type != "DMTK")
            continue;
        for (const RiffChunk &c : track.children) {
            if (c.id == "cmnd") {
                records(c, 10, [&](size_t at, size_t) {
                    DmCommand m;
                    m.time = c.s32(at);
                    m.measure = c.u16(at + 4);
                    m.beat = c.u8(at + 6);
                    m.command = c.u8(at + 7);
                    m.groove = c.u8(at + 8);
                    m.grooveRange = c.u8(at + 9);
                    out.commands.push_back(m);
                });
            } else if (c.id == "tetr") {
                records(c, 12, [&](size_t at, size_t size) {
                    double bpm = 0;
                    std::memcpy(&bpm, c.data + at + size - 8, 8);
                    if (bpm > 1 && bpm < 1000)
                        out.tempos.push_back({c.s32(at), bpm});
                });
            } else if (c.isList() && c.type == "sttr") {
                for (const RiffChunk *strf : c.lists("strf"))
                    if (const RiffChunk *dmrf = strf->findList("DMRF"); dmrf && out.style.file.empty())
                        out.style = reference(*dmrf);
            } else if (c.isList() && c.type == "pftr") {
                for (const RiffChunk *pfrf : c.lists("pfrf"))
                    if (const RiffChunk *dmrf = pfrf->findList("DMRF"); dmrf && out.chordMap.file.empty())
                        out.chordMap = reference(*dmrf);
            } else if (c.id == "tims") {
                records(c, 8, [&](size_t at, size_t) { out.timeSigs.emplace_back(c.s32(at), timeSig(c, at + 4)); });
            } else if (c.id == "mute") {
                records(c, 12,
                        [&](size_t at, size_t) { out.mutes.push_back({c.s32(at), c.s32(at + 4), c.s32(at + 8)}); });
            } else if (c.id == "RIFF" && c.type == "DMBT") {
                if (const RiffChunk *lbdl = c.findList("lbdl"))
                    for (const RiffChunk *lbnd : lbdl->lists("lbnd")) {
                        DmBand b;
                        if (const RiffChunk *h = lbnd->find("bdih"))
                            b.time = h->s32(0);
                        else if (const RiffChunk *h2 = lbnd->find("bd2h"))
                            b.time = h2->s32(0);
                        for (const RiffChunk &f : lbnd->children)
                            if (f.id == "RIFF" && f.type == "DMBD")
                                readBandForm(f, b);
                        out.bands.push_back(std::move(b));
                    }
            } else if (c.isList() && c.type == "cord") {
                const RiffChunk *crdh = c.find("crdh");
                const uint32_t key = crdh ? crdh->u32(0) : 0;
                for (const RiffChunk &crdb : c.children) {
                    if (crdb.id != "crdb")
                        continue;
                    const uint32_t chordSize = crdb.u32(0);
                    const size_t sub = 4 + chordSize; // the subchords' count, then their size
                    if (crdb.u32(sub) == 0)
                        continue;
                    const size_t first = sub + 8;
                    DmChord ch;
                    ch.time = crdb.s32(4 + 32); // after the chord's 16-character name
                    ch.chordPattern = crdb.u32(first);
                    ch.scalePattern = crdb.u32(first + 4);
                    ch.chordRoot = crdb.u8(first + 16);
                    ch.scaleRoot = crdb.u8(first + 17);
                    if (!ch.scalePattern)
                        ch.scalePattern = key & 0xffffff;
                    out.chords.push_back(ch);
                }
            } else if (c.id == "seqt") {
                // Chunks inside a chunk (as Microsoft notes): evtl, curl.
                size_t at = 0;
                while (at + 8 <= c.size) {
                    const std::string id(reinterpret_cast<const char *>(c.data + at), 4);
                    const uint32_t size = c.u32(at + 4);
                    RiffChunk sub;
                    sub.id = id;
                    sub.data = c.data + at + 8;
                    sub.size = std::min<size_t>(size, c.size - at - 8);
                    if (id == "evtl")
                        records(sub, 17, [&](size_t r, size_t) {
                            DmSequenceEvent e;
                            e.time = sub.s32(r) + sub.s16(r + 12);
                            e.duration = sub.s32(r + 4);
                            e.channel = int(sub.u32(r + 8));
                            e.status = sub.u8(r + 14);
                            e.data1 = sub.u8(r + 15);
                            e.data2 = sub.u8(r + 16);
                            out.sequence.push_back(e);
                        });
                    else if (id == "curl")
                        records(sub, 28, [&](size_t r, size_t) {
                            DmCurve cv;
                            cv.grid = sub.s32(r) + sub.s16(r + 16);
                            cv.duration = sub.s32(r + 4);
                            cv.channel = int(sub.u32(r + 12));
                            cv.startValue = sub.s16(r + 18);
                            cv.endValue = sub.s16(r + 20);
                            cv.type = sub.u8(r + 24);
                            cv.shape = sub.u8(r + 25);
                            cv.cc = sub.u8(r + 26);
                            out.sequenceCurves.push_back(cv);
                        });
                    at += 8 + size + (size & 1);
                }
            }
        }
    }
    std::sort(out.commands.begin(), out.commands.end(),
              [](const DmCommand &a, const DmCommand &b) { return a.time < b.time; });
    std::sort(out.bands.begin(), out.bands.end(), [](const DmBand &a, const DmBand &b) { return a.time < b.time; });
    return Error::success();
}

int dmMusicToMidi(uint16_t value, int mode, const DmChord &chord) {
    int key = 0;
    if (!(mode & (kScaleIntervals | kChordIntervals))) {
        // Neither scale nor chord intervals: the value is the key, over the chord's or key's root.
        key = value;
        if (mode & kChordRoot)
            key += chord.chordRoot % 12;
        else if (mode & kKeyRoot)
            key += chord.scaleRoot % 12;
    } else {
        int octave = value >> 12;
        int chordPos = value >> 8 & 15;
        int scalePos = value >> 4 & 15;
        int accidental = value & 15;
        if (octave > 14)
            octave -= 16; // -2 and -1
        if (accidental > 7)
            accidental -= 16;
        const int root = (mode & kChordRoot) ? chord.chordRoot : chord.scaleRoot;
        // The scale's notes as semitones above `root`, over four octaves.
        std::vector<int> scale;
        for (int i = 0; i < 48; ++i) {
            const int pitch = ((i - (root - chord.scaleRoot)) % 24 + 24) % 24; // into the two-octave pattern
            if (chord.scalePattern >> (pitch % 24) & 1)
                scale.push_back(i);
        }
        std::vector<int> tones;
        for (int i = 0; i < 24; ++i)
            if (chord.chordPattern >> i & 1)
                tones.push_back(i);
        int base;
        if ((mode & kChordIntervals) && chordPos < int(tones.size())) {
            base = tones[size_t(chordPos)];
        } else if (mode & kScaleIntervals) {
            // Melodic (or always-play past the chord's top): chord
            // positions as every other note of the scale.
            const size_t degree = size_t(chordPos) * 2;
            base = degree < scale.size() ? scale[degree] : 12 * int(degree / 7);
        } else {
            return -1; // past the chord's top in normal chord mode
        }
        // Up the scale from there.
        for (int s = 0; s < scalePos; ++s) {
            const auto next = std::upper_bound(scale.begin(), scale.end(), base);
            base = next != scale.end() ? *next : base + 2;
        }
        key = octave * 12 + root + base + accidental;
    }
    while (key < 0)
        key += 12;
    while (key > 127)
        key -= 12;
    return key;
}

const DmPattern *DmStyle::motif(const std::string &wanted) const {
    const DmPattern *found = nullptr;
    for (const DmPattern &p : patterns)
        if ((p.embellishment & kDmMotif) && p.name == wanted)
            found = &p;
    return found;
}

DmTimeSig DmSegment::timeSigAt(double tick) const {
    DmTimeSig sig = loadedStyle ? loadedStyle->timeSig : DmTimeSig{};
    for (const auto &[time, each] : timeSigs)
        if (time <= tick)
            sig = each;
    return sig;
}

const DmChord &DmSegment::chordAt(double tick) const {
    static const DmChord kNone;
    const DmChord *chord = &kNone;
    for (const DmChord &c : chords)
        if (c.time <= tick)
            chord = &c;
    return *chord;
}

std::optional<double> DmSegment::tempoAt(double tick) const {
    std::optional<double> tempo;
    if (!setsTempo)
        return tempo;
    if (loadedStyle && motif.empty())
        tempo = loadedStyle->tempo;
    for (const auto &[time, bpm] : tempos)
        if (time <= tick)
            tempo = bpm;
    return tempo;
}

std::pair<int, int> DmSegment::measureAt(double tick) const {
    // Measures are counted from where their time signature begins.
    int from = 0;
    int measures = 0;
    DmTimeSig sig = loadedStyle ? loadedStyle->timeSig : DmTimeSig{};
    for (const auto &[time, each] : timeSigs) {
        if (time > tick)
            break;
        const int length = std::max(1, sig.measureTicks());
        measures += (time - from + length - 1) / length;
        from = time;
        sig = each;
    }
    const int length = std::max(1, sig.measureTicks());
    const int more = int(std::max(0.0, tick - from)) / length;
    return {from + more * length, measures + more};
}

DmSegment dmSegmentOf(const MidiSequence &midi) {
    DmSegment out;
    // A file timed by the clock has the tempo that makes its ticks right.
    const double scale = midi.ticksPerQuarter ? double(kDmPulsesPerQuarter) / midi.ticksPerQuarter
                                              : midi.msPerTick * 120 / 60000 * kDmPulsesPerQuarter;
    const auto ticks = [&](double t) { return int(std::lround(t * scale)); };
    if (midi.events.empty() || !midi.ticksPerQuarter)
        out.tempos.emplace_back(0, 120);
    std::array<uint32_t, 16> bank{};
    std::array<bool, 16> chosen{};
    std::map<int, std::vector<size_t>> sounding; // channel and key -> notes to find the end of
    const auto program = [&](int time, int channel, uint32_t patch) {
        DmBand band;
        band.time = time;
        DmInstrument i;
        i.channel = channel;
        i.flags = DmInstrument::kPatch;
        i.patch = patch | (channel == 9 ? DlsInstrument::kDrums : 0);
        band.instruments.push_back(i);
        out.bands.push_back(std::move(band));
        chosen[size_t(channel)] = true;
    };
    for (const MidiSequence::Event &e : midi.events) {
        const int time = ticks(e.tick);
        if (e.tempo)
            out.tempos.emplace_back(time, 60e6 / e.tempo);
        const int status = int(e.message & 0xf0);
        if (!e.message || status == 0xf0)
            continue;
        const int channel = int(e.message & 15);
        const int data1 = int(e.message >> 8 & 0x7f);
        const int data2 = int(e.message >> 16 & 0x7f);
        const int key = channel << 8 | data1;
        if (status == 0x90 && data2 > 0) {
            if (!chosen[size_t(channel)])
                program(0, channel, 0);
            sounding[key].push_back(out.sequence.size());
            out.sequence.push_back({time, 0, channel, status, data1, data2});
        } else if (status == 0x80 || status == 0x90) {
            std::vector<size_t> &notes = sounding[key];
            if (!notes.empty()) {
                DmSequenceEvent &note = out.sequence[notes.front()];
                note.duration = std::max(1, time - note.time);
                notes.erase(notes.begin());
            }
        } else if (status == 0xc0) {
            program(time, channel, bank[size_t(channel)] | uint32_t(data1));
        } else {
            uint32_t &b = bank[size_t(channel)];
            if (status == 0xb0 && data1 == 0)
                b = (b & 0xff00) | uint32_t(data2) << 16;
            else if (status == 0xb0 && data1 == 32)
                b = (b & 0xff0000) | uint32_t(data2) << 8;
            out.sequence.push_back({time, 0, channel, status, data1, data2});
        }
    }
    out.length = std::max(1, ticks(midi.lengthTicks));
    for (const auto &[key, notes] : sounding)
        for (const size_t i : notes)
            out.sequence[i].duration = std::max(1, out.length - out.sequence[i].time);
    if (std::none_of(out.tempos.begin(), out.tempos.end(), [](const auto &t) { return t.first == 0; }))
        out.tempos.insert(out.tempos.begin(), {0, 120.0});
    std::stable_sort(out.bands.begin(), out.bands.end(),
                     [](const DmBand &a, const DmBand &b) { return a.time < b.time; });
    return out;
}

DmSegment dmMotifSegment(const std::shared_ptr<const DmStyle> &style, const std::string &name) {
    DmSegment out;
    const DmPattern *pattern = style ? style->motif(name) : nullptr;
    if (!pattern)
        return out;
    out.name = name;
    out.motif = name;
    out.loadedStyle = style;
    out.length = std::max(1, pattern->measures) * style->timeSig.measureTicks();
    out.repeats = pattern->repeats;
    out.playStart = pattern->playStart < out.length ? pattern->playStart : 0;
    out.loopStart = pattern->loopStart;
    out.loopEnd = pattern->loopEnd;
    out.resolution = pattern->resolution;
    return out;
}

DmPerformance::DmPerformance(int rate, Loader loader, uint32_t seed)
    : _rate(rate), _loader(std::move(loader)), _random(seed), _synth(rate) {
}

std::shared_ptr<const DmStyle> DmPerformance::style(const std::string &file) {
    if (auto it = _styles.find(file); it != _styles.end())
        return it->second;
    std::vector<uint8_t> data;
    auto s = std::make_shared<DmStyle>();
    if (!_loader || !_loader(file, data) || readDmStyle(data, *s))
        s.reset();
    else
        readCollections(s->bands);
    _styles[file] = s;
    return s;
}

void DmPerformance::readCollections(std::vector<DmBand> &bands) {
    for (DmBand &b : bands)
        for (DmInstrument &i : b.instruments) {
            const std::string &file = i.dls.file;
            if (file.empty() || i.collection)
                continue;
            auto [it, added] = _collections.try_emplace(file);
            if (added) {
                std::vector<uint8_t> data;
                auto c = std::make_shared<DlsCollection>();
                if (_loader && _loader(file, data) && !readDls(data, *c))
                    it->second = std::move(c);
            }
            i.collection = it->second;
        }
}

// General MIDI's instruments made now, as making one is too slow for the
// audio thread.
void DmPerformance::warm(const DmSegment &segment) const {
    if (!_instruments)
        return;
    const auto warmBands = [this](const std::vector<DmBand> &bands) {
        for (const DmBand &b : bands)
            for (const DmInstrument &i : b.instruments)
                if (!i.collection)
                    _instruments->patch(generalBankOf(i.patch, i.channel), i.patch & 0x7f);
    };
    warmBands(segment.bands);
    if (segment.loadedStyle)
        warmBands(segment.loadedStyle->bands);
}

int DmPerformance::channelOf(uint32_t channel) const {
    const auto mapped = _channelMap.find(channel);
    if (mapped != _channelMap.end())
        return mapped->second;
    return channel < uint32_t(kChannels) ? int(channel) : -1;
}

void DmPerformance::chooseInstrument(int channel, uint32_t patch,
                                     const std::shared_ptr<const DlsCollection> &collection) {
    std::shared_ptr<const DlsCollection> from = collection;
    const DlsInstrument *instrument = from ? from->find(bankOf(patch), patch & 0x7f) : nullptr;
    if (!instrument) {
        const auto own = _patches.find(patch);
        if (own != _patches.end()) {
            from = own->second.collection;
            instrument = own->second.instrument;
        }
    }
    const DlsCollection *waves = from.get();
    if (!instrument && _instruments) {
        const MidiInstruments::Patch general = _instruments->patch(generalBankOf(patch, channel), patch & 0x7f);
        from.reset();
        waves = general.collection;
        instrument = general.instrument;
    }
    if (!instrument)
        return;
    _synth.setInstrument(channel, waves, instrument);
    // A voice still sounding may be of the collection before.
    if (from)
        _kept.insert(from);
}

void DmPerformance::applyBand(const DmBand &band) {
    for (const DmInstrument &i : band.instruments) {
        const int channel = channelOf(uint32_t(i.channel));
        if (channel < 0)
            continue;
        if (i.flags & DmInstrument::kPatch)
            chooseInstrument(channel, i.patch, i.collection);
        if (i.flags & DmInstrument::kVolume)
            _synth.setVolume(channel, i.volume);
        if (i.flags & DmInstrument::kPan)
            _synth.setPan(channel, i.pan);
        if (i.flags & DmInstrument::kTranspose)
            _synth.setTranspose(channel, i.transpose);
    }
}

Error DmPerformance::load(const std::string &file, std::shared_ptr<const DmSegment> &out) {
    auto [it, added] = _segments.try_emplace(file);
    if (added) {
        std::vector<uint8_t> data;
        auto s = std::make_shared<DmSegment>();
        if (_loader && _loader(file, data) && !readDmSegment(data, *s)) {
            readCollections(s->bands);
            if (!s->style.file.empty())
                s->loadedStyle = style(s->style.file);
            it->second = std::move(s);
        }
    }
    out = it->second;
    if (!out)
        return Error::fail("can't read segment " + file);
    if (!out->style.file.empty() && !out->loadedStyle)
        return Error::fail("can't read style " + out->style.file);
    return Error::success();
}

Error DmPerformance::play(const std::string &file) {
    std::shared_ptr<const DmSegment> s;
    if (Error err = load(file, s))
        return err;
    Start how;
    how.boundary = Boundary::kMeasure;
    start(s, how);
    return Error::success();
}

Error DmPerformance::prepare(const std::string &file) {
    std::shared_ptr<const DmSegment> s;
    return load(file, s);
}

Error DmPerformance::playMotif(const std::string &styleFile, const std::string &motif, const std::string &bandFile) {
    const auto st = style(styleFile);
    if (!st)
        return Error::fail("can't read style " + styleFile);
    if (!st->motif(motif))
        return Error::fail("no motif " + motif + " in " + styleFile);
    auto segment = std::make_shared<DmSegment>(dmMotifSegment(st, motif));
    DmBand band;
    std::vector<uint8_t> data;
    if (!bandFile.empty() && _loader && _loader(bandFile, data) && !readDmBand(data, band))
        segment->bands.push_back(std::move(band));
    readCollections(segment->bands);
    if (!primary())
        return Error::fail("no segment playing");
    Start how;
    how.secondary = true;
    start(segment, how);
    return Error::success();
}

uint32_t DmPerformance::start(std::shared_ptr<const DmSegment> segment, const Start &how) {
    if (!segment)
        return 0;
    warm(*segment);
    std::lock_guard<std::mutex> lock(_mutex);
    Playing p;
    p.id = ++_lastId;
    p.how = how;
    p.segment = std::move(segment);
    p.stopTick = kNever;
    const bool queued = how.queued && !how.secondary &&
                        (primaryPlaying() || std::any_of(_waiting.begin(), _waiting.end(),
                                                         [](const Playing &w) { return !w.how.secondary; }));
    p.startTick = queued ? kNever : resolveHeld(std::max(how.tick, _performanceTick), how.boundary);
    if (!how.secondary && !queued)
        _waiting.erase(
            std::remove_if(_waiting.begin(), _waiting.end(),
                           [&](const Playing &w) { return !w.how.secondary && w.startTick >= p.startTick - kSlack; }),
            _waiting.end());
    _waiting.push_back(std::move(p));
    return _lastId;
}

void DmPerformance::stop(uint32_t playing, double tick, Boundary boundary) {
    std::lock_guard<std::mutex> lock(_mutex);
    const double at = resolveHeld(std::max(tick, _performanceTick), boundary);
    _waiting.erase(std::remove_if(_waiting.begin(), _waiting.end(),
                                  [&](const Playing &w) { return (!playing || w.id == playing) && w.startTick >= at; }),
                   _waiting.end());
    for (std::vector<Playing> *list : {&_waiting, &_playing})
        for (Playing &p : *list)
            if (!playing || p.id == playing)
                p.stopTick = at;
    if (at > _performanceTick)
        return;
    for (size_t i = _playing.size(); i-- > 0;)
        if (!playing || _playing[i].id == playing)
            end(i, DmNotice::kAborted, true);
    if (!playing) {
        // The program's own events, and what's left of segments over.
        _events.erase(
            std::remove_if(_events.begin(), _events.end(), [](const Timed &e) { return e.event != Event::kNotice; }),
            _events.end());
        _synth.releaseAll();
        for (int c = 0; c < kChannels; ++c)
            control(c, kResetControllers, 0);
    }
}

void DmPerformance::replace(const std::shared_ptr<const DmSegment> &from, const std::shared_ptr<const DmSegment> &to) {
    if (!to)
        return;
    warm(*to);
    std::lock_guard<std::mutex> lock(_mutex);
    for (std::vector<Playing> *list : {&_waiting, &_playing})
        for (Playing &p : *list) {
            if (p.segment != from)
                continue;
            p.segment = to;
            p.pattern = nullptr;
            p.bandIndex = std::min(p.bandIndex, to->bands.size());
            if (list == &_playing && (!p.how.secondary || p.how.control))
                _tempo = to->tempoAt(p.windowFrom + _performanceTick - p.windowStart).value_or(_tempo);
        }
}

std::optional<DmPerformance::Position> DmPerformance::position(uint32_t playing) const {
    std::lock_guard<std::mutex> lock(_mutex);
    for (const Playing &p : _waiting)
        if (p.id == playing)
            return Position{true, double(p.segment->playStart), p.startTick - p.segment->playStart};
    for (const Playing &p : _playing)
        if (p.id == playing)
            return Position{false, p.windowFrom + _performanceTick - p.windowStart, p.startTick - p.segment->playStart};
    return std::nullopt;
}

const DmPerformance::Playing *DmPerformance::primaryPlaying() const {
    for (const Playing &p : _playing)
        if (!p.how.secondary)
            return &p;
    return nullptr;
}

uint32_t DmPerformance::primary() const {
    std::lock_guard<std::mutex> lock(_mutex);
    const Playing *p = primaryPlaying();
    return p ? p->id : 0;
}

double DmPerformance::tick() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _performanceTick;
}

double DmPerformance::resolve(double tick, Boundary boundary) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return resolveHeld(tick, boundary);
}

double DmPerformance::resolveHeld(double tick, Boundary boundary) const {
    const Playing *p = primaryPlaying();
    if (!p || boundary == Boundary::kNow)
        return tick;
    const double at = p->windowFrom + tick - p->windowStart;
    const DmTimeSig sig = p->segment->timeSigAt(at);
    const int step = boundary == Boundary::kMeasure ? sig.measureTicks()
                     : boundary == Boundary::kBeat  ? sig.beatTicks()
                                                    : sig.gridLength();
    const double from = p->segment->measureAt(at).first;
    const double steps = std::ceil((at - from) / std::max(1, step) - kSlack);
    return tick + std::max(0.0, from + steps * std::max(1, step) - at);
}

double DmPerformance::secondsToHeld(double tick) const {
    double at = _performanceTick;
    double tempo = _tempo;
    double seconds = 0;
    const auto advance = [&](double to) {
        seconds += (to - at) * 60 / (tempo * _masterTempo * kDmPulsesPerQuarter);
        at = to;
    };
    for (const Timed &e : _events)
        if (e.event == Event::kTempo && e.tick > at && e.tick < tick) {
            advance(e.tick);
            tempo = e.value;
        }
    advance(tick);
    return seconds;
}

double DmPerformance::secondsTo(double tick) const {
    std::lock_guard<std::mutex> lock(_mutex);
    return secondsToHeld(tick);
}

double DmPerformance::tickIn(double seconds) const {
    std::lock_guard<std::mutex> lock(_mutex);
    double at = _performanceTick;
    double tempo = _tempo;
    double left = seconds;
    const auto ticksASecond = [&] { return tempo * _masterTempo * kDmPulsesPerQuarter / 60; };
    for (const Timed &e : _events)
        if (e.event == Event::kTempo && e.tick > at && (e.tick - at) / ticksASecond() < left) {
            left -= (e.tick - at) / ticksASecond();
            at = e.tick;
            tempo = e.value;
        }
    return at + left * ticksASecond();
}

double DmPerformance::tempo() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _tempo;
}

void DmPerformance::setMasterTempo(double factor) {
    std::lock_guard<std::mutex> lock(_mutex);
    _masterTempo = std::clamp(factor, 0.01, 100.0);
}

void DmPerformance::setMasterGroove(int offset) {
    std::lock_guard<std::mutex> lock(_mutex);
    _masterGroove = std::clamp(offset, -100, 100);
}

bool DmPerformance::playing() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return primaryPlaying() || !_waiting.empty();
}

std::string DmPerformance::current() const {
    std::lock_guard<std::mutex> lock(_mutex);
    const Playing *p = primaryPlaying();
    return p ? p->segment->name : std::string();
}

void DmPerformance::setVolume(float volume) {
    std::lock_guard<std::mutex> lock(_mutex);
    _volume = std::max(0.0f, volume);
}

// --- the program's own events ---

void DmPerformance::sortEvents() {
    std::stable_sort(_events.begin(), _events.end(), [](const Timed &a, const Timed &b) {
        return a.tick != b.tick ? a.tick < b.tick : a.event < b.event;
    });
}

void DmPerformance::add(Timed event) {
    event.tick = std::max(event.tick, _performanceTick);
    _events.push_back(std::move(event));
}

void DmPerformance::addMessage(double tick, int channel, int status, int data1, int data2) {
    if ((status & 0xf0) == 0xc0 && _instruments) // made now, as warm() does
        _instruments->patch(generalBankOf(0, channel), uint32_t(data1 & 0x7f));
    std::lock_guard<std::mutex> lock(_mutex);
    if (channel < 0 || channel >= kChannels)
        return;
    Timed e{tick, Event::kNoteOff, 0, channel, data1 & 0x7f, data2 & 0x7f};
    switch (status & 0xf0) {
    case 0x80:
        break;
    case 0x90:
        if (data2 & 0x7f)
            e.event = Event::kNoteOn;
        break;
    case 0xb0:
        e.event = Event::kController;
        break;
    case 0xc0:
        e.event = Event::kProgram;
        break;
    case 0xe0:
        e.event = Event::kBend;
        e.value = (data2 & 0x7f) << 7 | (data1 & 0x7f);
        break;
    default:
        return;
    }
    add(std::move(e));
    sortEvents();
}

void DmPerformance::addNote(double tick, int channel, int key, int velocity, int duration) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (channel < 0 || channel >= kChannels || velocity <= 0)
        return;
    const double at = std::max(tick, _performanceTick);
    add({at, Event::kNoteOn, 0, channel, key, std::min(velocity, 127)});
    add({at + std::max(1, duration), Event::kNoteOff, 0, channel, key});
    sortEvents();
}

void DmPerformance::addTempo(double tick, double tempo) {
    std::lock_guard<std::mutex> lock(_mutex);
    add({tick, Event::kTempo, 0, 0, 0, 0, std::clamp(tempo, 1.0, 1000.0)});
    sortEvents();
}

void DmPerformance::addCurve(double tick, int channel, const DmCurve &curve) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (channel >= 0 && channel < kChannels)
        addCurveEvents(curve, std::max(tick, _performanceTick), channel, 0);
    sortEvents();
}

void DmPerformance::addTranspose(double tick, int channel, int semitones) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (channel >= 0 && channel < kChannels)
        add({tick, Event::kTranspose, 0, channel, semitones});
    sortEvents();
}

void DmPerformance::setPatch(uint32_t patch, std::shared_ptr<const DlsCollection> collection,
                             const DlsInstrument *instrument) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (instrument && collection)
        _patches[patch] = {std::move(collection), instrument};
    else
        _patches.erase(patch);
}

void DmPerformance::mapChannel(uint32_t channel, int to) {
    std::lock_guard<std::mutex> lock(_mutex);
    _channelMap[channel] = to < kChannels ? to : -1;
}

void DmPerformance::keepNotices(bool keep, double almostSeconds) {
    std::lock_guard<std::mutex> lock(_mutex);
    _keepNotices = keep;
    _almostSeconds = std::max(0.0, almostSeconds);
}

std::vector<DmNotice> DmPerformance::takeNotices() {
    std::lock_guard<std::mutex> lock(_mutex);
    return std::exchange(_notices, {});
}

bool DmPerformance::hasNotices() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return !_notices.empty();
}

void DmPerformance::notice(DmNotice::Kind kind, int option, uint32_t playing, int beat) {
    constexpr size_t kMost = 1024; // a program that stops asking gets no more
    if (_keepNotices && _notices.size() < kMost)
        _notices.push_back({kind, option, _performanceTick, beat, playing});
}

// --- composing ---

void DmPerformance::begin(Playing p) {
    if (!p.how.secondary) {
        for (size_t i = _playing.size(); i-- > 0;)
            if (!_playing[i].how.secondary)
                end(i, DmNotice::kEnded, true);
        _variationState.clear();
        _instanceVariation.clear();
    }
    const DmSegment &s = *p.segment;
    if (_playing.empty())
        notice(DmNotice::Kind::kPerformance, DmNotice::kMusicStarted, 0);
    notice(DmNotice::Kind::kSegment, DmNotice::kStarted, p.id);
    p.startTick = p.composedTo = p.windowStart = _performanceTick;
    p.segmentTick = p.windowFrom = s.playStart;
    p.repeatsLeft = s.repeats;
    for (const DmCommand &c : s.commands)
        if (c.time < s.playStart && c.groove > 0)
            p.groove = c.groove;
    if (!p.how.secondary || p.how.control)
        _tempo = s.tempoAt(s.playStart).value_or(_tempo);
    if (!p.how.secondary && s.bands.empty() && s.loadedStyle && !s.loadedStyle->bands.empty())
        applyBand(s.loadedStyle->bands.front());
    _playing.push_back(std::move(p));
}

void DmPerformance::end(size_t index, int option, bool cut) {
    const Playing p = std::move(_playing[index]);
    _playing.erase(_playing.begin() + std::ptrdiff_t(index));
    if (cut) {
        for (const Timed &e : _events)
            if (e.playing == p.id && e.event == Event::kNoteOff)
                dispatch(e);
        _events.erase(std::remove_if(_events.begin(), _events.end(), [&](const Timed &e) { return e.playing == p.id; }),
                      _events.end());
        for (int c = 0; c < kChannels; ++c)
            if (p.channels[size_t(c)])
                _synth.setSustain(c, false);
    }
    notice(DmNotice::Kind::kSegment, option, p.id);
    if (_playing.empty())
        notice(DmNotice::Kind::kPerformance, DmNotice::kMusicStopped, 0);
    // The next one queued follows on, but not from one whose place another takes.
    if (p.how.secondary || cut)
        return;
    for (Playing &w : _waiting)
        if (!w.how.secondary && w.startTick == kNever) {
            w.startTick = _performanceTick;
            break;
        }
}

const DmChord &DmPerformance::chordFor(const Playing &p, double tick) const {
    // The control segment's: the primary one, unless a secondary one took
    // over; its own, over one with none.
    const Playing *control = &p;
    if (p.how.secondary && !p.how.control) {
        control = primaryPlaying();
        for (const Playing &each : _playing)
            if (each.how.control && !each.segment->chords.empty())
                control = &each;
        if (!control || control->segment->chords.empty())
            control = &p;
    }
    return control->segment->chordAt(control->windowFrom + tick - control->windowStart);
}

void DmPerformance::choosePattern(Playing &p, int measure) {
    const DmSegment &s = *p.segment;
    if (!s.loadedStyle)
        return;
    const DmStyle &style = *s.loadedStyle;
    if (!s.motif.empty()) {
        if (!p.pattern || p.measuresLeft <= 0) {
            p.pattern = style.motif(s.motif);
            p.measuresLeft = p.pattern ? p.pattern->measures : 0;
        }
        return;
    }
    // A command at this measure: its groove level (randomised within its
    // range), and any embellishment it asks for.
    const DmCommand *command = nullptr;
    for (const DmCommand &c : s.commands)
        if (c.measure == measure)
            command = &c;
    int wanted = 0;
    if (command) {
        if (command->groove > 0) {
            const int range = command->grooveRange & ~1;
            p.groove =
                command->groove + (range ? std::uniform_int_distribution<int>(-range / 2, range / 2)(_random) : 0);
            p.groove = std::clamp(p.groove, 1, 100);
        }
        switch (command->command) {
        case kCommandFill:
            wanted = kDmFill;
            break;
        case kCommandIntro:
            wanted = kDmIntro;
            break;
        case kCommandBreak:
            wanted = kDmBreak;
            break;
        case kCommandEnd:
            wanted = kDmEnd;
            break;
        case kEndAndIntro:
            wanted = kDmEnd | kDmIntro;
            break;
        default:
            break;
        }
        notice(DmNotice::Kind::kCommand, wanted ? DmNotice::kEmbellishment : DmNotice::kGroove, p.id);
    }
    const int groove = std::clamp(p.groove + _masterGroove, 1, 100);
    const bool fits = p.pattern && groove >= p.pattern->grooveBottom && groove <= p.pattern->grooveTop;
    if (p.pattern && p.measuresLeft > 0 && !wanted && fits)
        return; // the pattern plays on
    // Candidates: of the kind asked for (else plain ones), at the groove
    // level (else those nearest it).
    std::vector<const DmPattern *> best;
    int bestDistance = 1 << 30;
    for (int pass = 0; pass < 2 && best.empty(); ++pass)
        for (const DmPattern &pt : style.patterns) {
            if (pt.embellishment & kDmMotif)
                continue;
            if (pass == 0 ? !(wanted ? (pt.embellishment & wanted) : pt.embellishment == 0) : pt.embellishment != 0)
                continue;
            const int distance =
                groove < pt.grooveBottom ? pt.grooveBottom - groove : std::max(0, groove - pt.grooveTop);
            if (distance < bestDistance) {
                best.clear();
                bestDistance = distance;
            }
            if (distance == bestDistance)
                best.push_back(&pt);
        }
    if (best.empty())
        return;
    p.pattern = best[std::uniform_int_distribution<size_t>(0, best.size() - 1)(_random)];
    p.measuresLeft = p.pattern->measures;
}

void DmPerformance::addCurveEvents(const DmCurve &c, double start, int channel, uint32_t playing) {
    const int steps = c.shape == kShapeInstant || c.duration <= 0 ? 0 : std::max(1, c.duration / kCurveStep);
    for (int s = 0; s <= steps; ++s) {
        Timed e;
        e.tick = start + (steps ? double(c.duration) * s / steps : 0);
        e.playing = playing;
        e.channel = channel;
        const float share = steps ? curveShape(c.shape, float(s) / float(steps)) : 1;
        e.value = c.startValue + (c.endValue - c.startValue) * double(share);
        if (c.type == kCurvePitchBend) {
            e.event = Event::kBend;
        } else if (c.type == kCurveController) {
            e.event = Event::kController;
            e.data1 = c.cc;
            e.data2 = int(std::lround(e.value));
        } else {
            continue;
        }
        add(std::move(e));
    }
}

void DmPerformance::addNoteEvents(Playing &p, double tick, int channel, int key, int velocity, int duration) {
    // A mute track's word on the channel.
    const double at = p.windowFrom + tick - p.windowStart;
    int mapped = channel;
    for (const DmMute &m : p.segment->mutes)
        if (m.channel == channel && m.time <= at)
            mapped = m.mapped;
    const int to = mapped < 0 ? -1 : channelOf(uint32_t(mapped));
    if (to < 0)
        return;
    tick = std::max(tick, _performanceTick);
    p.channels[size_t(to)] = true;
    add({tick, Event::kNoteOn, p.id, to, key, std::clamp(velocity, 1, 127)});
    add({tick + std::max(1, duration), Event::kNoteOff, p.id, to, key});
}

// Which of its variations a pattern's part plays, chosen as the pattern
// starts; parts with a lock id share theirs.
int DmPerformance::chooseVariation(const DmPattern &pattern, size_t partRef, bool anew, std::map<int, int> &locked) {
    const DmPartRef &ref = pattern.parts[partRef];
    const VariationKey key{&pattern, partRef};
    if (!anew && _instanceVariation.count(key))
        return _instanceVariation[key];
    std::vector<int> choices = ref.variations;
    if (choices.empty())
        choices.push_back(0);
    int chosen;
    if (ref.lockId && locked.count(ref.lockId)) {
        chosen = locked[ref.lockId];
    } else {
        const auto last = _variationState.find(key);
        const int previous = last != _variationState.end() ? last->second : -1;
        const auto pick = [&] {
            return choices[std::uniform_int_distribution<size_t>(0, choices.size() - 1)(_random)];
        };
        switch (ref.randomVariation) {
        case 0:   // in order
        case 2: { // in order from a random start
            auto at = std::find(choices.begin(), choices.end(), previous);
            if (at == choices.end())
                chosen = ref.randomVariation == 0 ? choices.front() : pick();
            else
                chosen = ++at == choices.end() ? choices.front() : *at;
            break;
        }
        default: // at random; the no-repeat modes never the last one again
            chosen = pick();
            if (ref.randomVariation >= 3 && choices.size() > 1 && chosen == previous) {
                const size_t i = size_t(std::find(choices.begin(), choices.end(), chosen) - choices.begin());
                chosen = choices[(i + 1) % choices.size()];
            }
            break;
        }
        if (ref.lockId)
            locked[ref.lockId] = chosen;
    }
    _variationState[key] = chosen;
    _instanceVariation[key] = chosen;
    return chosen;
}

// One of the pattern's measures, which begins at the tick `start`: what's
// from `from` to before `to` in it.
void DmPerformance::addPattern(Playing &p, int measureInPattern, double start, double from, double to) {
    const DmPattern &pattern = *p.pattern;
    std::map<int, int> locked;
    for (size_t r = 0; r < pattern.parts.size(); ++r) {
        const DmPartRef &ref = pattern.parts[r];
        const DmPart &part = p.segment->loadedStyle->parts[ref.part];
        const uint32_t mask = uint32_t(1) << chooseVariation(pattern, r, measureInPattern == 0, locked);
        const int measure = measureInPattern % std::max(1, part.measures);
        const int measureTicks = std::max(1, part.timeSig.measureTicks());
        const auto within = [&](int at) {
            const int offset = at - measure * measureTicks;
            return at / measureTicks == measure && offset >= from && offset < to;
        };
        for (const DmNote &n : part.notes) {
            const int at = part.timeSig.gridTicks(n.grid);
            if (!(n.variations & mask) || !within(at))
                continue;
            const double grid = start + double(at - measure * measureTicks);
            double tick = grid + n.offset;
            if (n.timeRange) {
                const int range = actualRange(n.timeRange) / 2;
                tick += std::uniform_int_distribution<int>(-range, range)(_random);
            }
            int duration = n.duration;
            if (n.durationRange) {
                const int range = actualRange(n.durationRange) / 2;
                duration += std::uniform_int_distribution<int>(-range, range)(_random);
            }
            int velocity = n.velocity;
            if (n.velocityRange)
                velocity += std::uniform_int_distribution<int>(-n.velocityRange / 2, n.velocityRange / 2)(_random);
            const int mode = n.playMode == kPartsMode ? part.playMode : n.playMode;
            const int key = dmMusicToMidi(n.musicValue, mode, chordFor(p, grid));
            if (key >= 0)
                addNoteEvents(p, tick, ref.channel, key, velocity, duration);
        }
        const int channel = channelOf(uint32_t(ref.channel));
        for (const DmCurve &c : part.curves) {
            const int at = part.timeSig.gridTicks(c.grid);
            if ((c.variations & mask) && within(at) && channel >= 0)
                addCurveEvents(c, std::max(_performanceTick, start + double(at - measure * measureTicks + c.offset)),
                               channel, p.id);
        }
    }
}

// The segment's own bands, tempos, notes and curves from `from` to before
// `to`; a segment tick t is the performance's `base` + t.
void DmPerformance::composeSequence(Playing &p, double from, double to, double base) {
    const DmSegment &s = *p.segment;
    for (; p.bandIndex < s.bands.size() && s.bands[p.bandIndex].time < to; ++p.bandIndex) {
        const DmBand &band = s.bands[p.bandIndex];
        Timed e{base + std::max(from, double(band.time)), Event::kBand, p.id};
        e.band = std::shared_ptr<const DmBand>(p.segment, &band);
        add(std::move(e));
    }
    const auto due = [&](double time) { return time >= from && time < to; };
    if (s.setsTempo && (!p.how.secondary || p.how.control))
        for (const auto &[time, bpm] : s.tempos)
            if (due(time))
                add({base + time, Event::kTempo, p.id, 0, 0, 0, bpm});
    for (const DmSequenceEvent &e : s.sequence) {
        if (!due(e.time))
            continue;
        const int status = e.status & 0xf0;
        if (status == 0x90 && e.data2 > 0) {
            addNoteEvents(p, base + e.time, e.channel, e.data1, e.data2, e.duration);
            continue;
        }
        const int channel = channelOf(uint32_t(e.channel));
        if (channel < 0)
            continue;
        p.channels[size_t(channel)] = true;
        if (status == 0xb0)
            add({base + e.time, Event::kController, p.id, channel, e.data1, e.data2});
        else if (status == 0xc0)
            add({base + e.time, Event::kProgram, p.id, channel, e.data1});
        else if (status == 0xe0)
            add({base + e.time, Event::kBend, p.id, channel, 0, 0, double(e.data2 << 7 | e.data1)});
    }
    for (const DmCurve &c : s.sequenceCurves)
        if (const int channel = channelOf(uint32_t(c.channel)); due(c.grid) && channel >= 0)
            addCurveEvents(c, base + c.grid, channel, p.id);
}

void DmPerformance::composeNotices(const Playing &p, double from, double to, double base) {
    if (!_keepNotices)
        return;
    const DmSegment &s = *p.segment;
    const auto at = [&](double tick, DmNotice::Kind kind, int option, int beat = 0) {
        add({base + tick, Event::kNotice, p.id, beat, int(kind), option});
    };
    for (const DmChord &c : s.chords)
        if (c.time >= from && c.time < to)
            at(c.time, DmNotice::Kind::kChord, 0);
    if (!p.how.secondary) {
        const int beat = std::max(1, s.timeSigAt(from).beatTicks());
        const int measure = s.measureAt(from).first;
        for (int b = 0; measure + b * beat < to; ++b)
            if (measure + b * beat >= from)
                at(measure + b * beat, DmNotice::Kind::kMeasureBeat, 0, b);
    }
    // Known once the last of it is composed.
    if (!p.repeatsLeft && to >= s.length) {
        const double early = _almostSeconds * _tempo * _masterTempo * kDmPulsesPerQuarter / 60;
        at(s.length - early, DmNotice::Kind::kSegment, DmNotice::kAlmostEnded);
    }
}

// Composes the next measure, or as much of it as there is; false if the
// segment is over.
bool DmPerformance::compose(Playing &p) {
    const DmSegment &s = *p.segment;
    const int length = std::max(1, s.length); // one with no length, a band's, lasts long enough to take effect
    const int loopEnd = s.loopEnd > s.loopStart ? std::min(s.loopEnd, length) : length;
    if (p.segmentTick >= loopEnd && p.repeatsLeft != 0 && loopEnd > s.loopStart) {
        if (p.repeatsLeft > 0)
            --p.repeatsLeft;
        p.segmentTick = s.loopStart;
        p.measuresLeft = 0;
        p.bandIndex = size_t(std::lower_bound(s.bands.begin(), s.bands.end(), s.loopStart,
                                              [](const DmBand &b, int time) { return b.time < time; }) -
                             s.bands.begin());
        notice(DmNotice::Kind::kSegment, DmNotice::kLooped, p.id);
    }
    if (p.segmentTick >= length)
        return false;
    const double from = p.segmentTick;
    const auto [measureStart, measure] = s.measureAt(from);
    double to = measureStart + std::max(1, s.timeSigAt(from).measureTicks());
    for (const auto &[time, sig] : s.timeSigs)
        if (time > from)
            to = std::min(to, double(time));
    to = std::min(to, double(p.repeatsLeft != 0 && from < loopEnd ? loopEnd : length));
    const double base = p.composedTo - from;
    p.windowFrom = from;
    p.windowStart = p.composedTo;
    composeSequence(p, from, to, base);
    choosePattern(p, measure);
    if (p.pattern) {
        addPattern(p, p.pattern->measures - p.measuresLeft, base + measureStart, from - measureStart,
                   to - measureStart);
        --p.measuresLeft;
    }
    composeNotices(p, from, to, base);
    sortEvents();
    p.segmentTick = to;
    p.composedTo = base + to;
    return true;
}

// Everything due by now: segments stopped, started and composed on.
void DmPerformance::bringUpToDate() {
    const double now = _performanceTick + kSlack;
    for (size_t i = _playing.size(); i-- > 0;)
        if (_playing[i].stopTick <= now)
            end(i, DmNotice::kAborted, true);
    // Those that end first, so one queued after them can start at once.
    const auto composeDue = [&] {
        for (size_t i = 0; i < _playing.size();)
            if (_playing[i].composedTo <= now && !compose(_playing[i]))
                end(i, DmNotice::kEnded, false);
            else
                ++i;
    };
    const auto beginDue = [&](bool secondary) {
        for (size_t i = 0; i < _waiting.size();)
            if (_waiting[i].how.secondary == secondary && _waiting[i].startTick <= now) {
                Playing p = std::move(_waiting[i]);
                _waiting.erase(_waiting.begin() + std::ptrdiff_t(i));
                begin(std::move(p));
            } else {
                ++i;
            }
    };
    beginDue(false);
    composeDue();
    beginDue(false);
    beginDue(true);
    composeDue();
}

// --- playing ---

void DmPerformance::control(int channel, int controller, int value) {
    Channel &c = _channels[size_t(channel)];
    switch (controller) {
    case 0:
        c.bank = (c.bank & 0xff00) | uint32_t(value) << 16;
        break;
    case 32:
        c.bank = (c.bank & 0xff0000) | uint32_t(value) << 8;
        break;
    case 1:
        _synth.setModWheel(channel, value);
        break;
    case 6:
        if (c.parameter == 0)
            c.bendRange = value;
        break;
    case 7:
        _synth.setVolume(channel, value);
        break;
    case 10:
        _synth.setPan(channel, value);
        break;
    case 11:
        _synth.setExpression(channel, value);
        break;
    case 64:
        _synth.setSustain(channel, value >= 64);
        break;
    case 100:
        c.parameter = (c.parameter & 0x3f80) | value;
        break;
    case 101:
        c.parameter = (c.parameter & 0x7f) | value << 7;
        break;
    case 120:
        _synth.allNotesOff(channel);
        break;
    case kResetControllers:
        c.parameter = 0x3fff;
        _synth.setModWheel(channel, 0);
        _synth.setExpression(channel, 127);
        _synth.setSustain(channel, false);
        _synth.setPitchBend(channel, 0);
        break;
    case 123:
        _synth.releaseAll(channel);
        break;
    default:
        break;
    }
}

void DmPerformance::dispatch(const Timed &e) {
    switch (e.event) {
    case Event::kNoteOff:
        _synth.noteOff(e.channel, e.data1);
        break;
    case Event::kNoteOn:
        _synth.noteOn(e.channel, e.data1, e.data2);
        break;
    case Event::kTempo:
        _tempo = e.value;
        break;
    case Event::kBand:
        applyBand(*e.band);
        break;
    case Event::kTranspose:
        _synth.setTranspose(e.channel, e.data1);
        break;
    case Event::kController:
        control(e.channel, e.data1, std::clamp(e.data2, 0, 127));
        break;
    case Event::kProgram: {
        const uint32_t drums = e.channel % 16 == 9 ? DlsInstrument::kDrums : 0;
        chooseInstrument(e.channel, drums | _channels[size_t(e.channel)].bank | uint32_t(e.data1), nullptr);
        break;
    }
    case Event::kBend:
        _synth.setPitchBend(e.channel, float((e.value - 8192) / 8192 * _channels[size_t(e.channel)].bendRange));
        break;
    case Event::kNotice:
        notice(DmNotice::Kind(e.data1), e.data2, e.playing, e.channel);
        break;
    }
}

double DmPerformance::ticksPerFrame() const {
    return _tempo * _masterTempo / 60 * kDmPulsesPerQuarter / _rate;
}

void DmPerformance::read(int16_t *out, int frames, int /*rate*/) {
    std::vector<float> mixed(size_t(frames) * 2, 0.0f);
    render(mixed.data(), frames);
    for (size_t i = 0; i < mixed.size(); ++i)
        out[i] = int16_t(std::lround(std::clamp(mixed[i], -1.0f, 1.0f) * 32767.0f));
}

void DmPerformance::render(float *out, int frames) {
    std::lock_guard<std::mutex> lock(_mutex);
    int done = 0;
    while (done < frames) {
        bringUpToDate();
        // One by one, as what one does may need an event taken back.
        while (!_events.empty() && _events.front().tick <= _performanceTick + kSlack) {
            const Timed e = std::move(_events.front());
            _events.erase(_events.begin());
            dispatch(e);
        }
        double next = kNever;
        if (!_events.empty())
            next = _events.front().tick;
        for (const Playing &p : _playing)
            next = std::min({next, p.composedTo, p.stopTick});
        for (const Playing &p : _waiting)
            next = std::min(next, p.startTick);
        const double step = ticksPerFrame();
        const int left = frames - done;
        const double wanted = std::ceil((next - _performanceTick) / step - kSlack);
        const int n = wanted < left ? std::max(1, int(wanted)) : left;
        _synth.render(out + 2 * done, size_t(n), _volume * kMasterGain);
        _performanceTick += n * step;
        done += n;
    }
}

} // namespace reluva::audio
