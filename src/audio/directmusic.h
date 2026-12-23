// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/dls.h"
#include "audio/general_midi.h"
#include "audio/midi.h"
#include "audio/mixer.h"
#include "audio/synth.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::audio {

// DirectMusic's style-based music: segments (.sgt) whose command track
// asks a style (.sty) for patterns at groove levels, whose parts' notes,
// as music values, become MIDI notes over the chord, played by bands of
// DLS instruments. See docs/common/audio/directmusic.md.

/** Music time's ticks per quarter note. */
constexpr int kDmPulsesPerQuarter = 768;

/** A time signature, and the grid notes are placed on. */
struct DmTimeSig {
    int beatsPerMeasure = 4;
    int beat = 4; // the note a beat is (4: a quarter)
    int gridsPerBeat = 4;
    /** A beat's and a measure's ticks; a beat of 0 counts as a 256th note. */
    ///@{
    int beatTicks() const { return beat > 0 ? kDmPulsesPerQuarter * 4 / beat : kDmPulsesPerQuarter / 64; }
    int measureTicks() const { return beatsPerMeasure * beatTicks(); }
    ///@}
    /**
     * A grid position to ticks (Microsoft's formula: whole beats, then
     * the grids left over).
     */
    int gridTicks(int grid) const;
    /** A grid's ticks. */
    int gridLength() const { return beatTicks() / (gridsPerBeat > 0 ? gridsPerBeat : 1); }
};

/** A reference to another file (DMRF): its name and file name, and the object's own identifier if it's given. */
struct DmReference {
    std::optional<std::array<uint8_t, 16>> guid;
    std::string name;
    std::string file;
};

/** One instrument of a band: the DLS patch a channel plays, and its controls. */
struct DmInstrument {
    /** `flags` that say which of the others count (DMUS_IO_INST_*). */
    enum : uint32_t { kPatch = 1, kPan = 0x20, kVolume = 0x40, kTranspose = 0x80 };
    uint32_t patch = 0; // MSB << 16 | LSB << 8 | program, and bit 31 for drums
    int channel = 0;
    uint32_t flags = 0;
    int pan = 64;
    int volume = 100;
    int transpose = 0;
    DmReference dls;
    /** The collection `dls` names, once it's read; without one it's a General MIDI instrument. */
    std::shared_ptr<const DlsCollection> collection;
};

/** A band: the instruments to set, at a time in the segment (ticks). */
struct DmBand {
    int time = 0;
    std::string name;
    std::vector<DmInstrument> instruments;
};

/** A note of a style's part, as a music value on the part's grid. */
struct DmNote {
    int grid = 0;
    uint32_t variations = 0;
    int duration = 0;
    int offset = 0;
    uint16_t musicValue = 0;
    int velocity = 100;
    int timeRange = 0;
    int durationRange = 0;
    int velocityRange = 0;
    int playMode = 16; // 16: the part's
};

/** A controller or pitch bend curve, of a style's part or a sequence track. */
struct DmCurve {
    int grid = 0; // or, in a sequence track, ticks
    uint32_t variations = 0;
    int duration = 0;
    int offset = 0;
    int startValue = 0;
    int endValue = 0;
    int type = 0;
    int shape = 0;
    int cc = 0;
    int channel = 0; // in a sequence track
};

/** A style's part: its notes and curves, in up to 32 variations. */
struct DmPart {
    std::array<uint8_t, 16> guid{};
    DmTimeSig timeSig;
    std::array<uint32_t, 32> variationChoices{};
    int measures = 1;
    int playMode = 0;
    std::vector<DmNote> notes;
    std::vector<DmCurve> curves;
    /** The variations in use (any chord bit set), in order. */
    std::vector<int> variations() const;
};

/** A pattern's use of a part: on which channel, and how its variation is chosen. */
struct DmPartRef {
    size_t part = 0; // into DmStyle::parts
    int channel = 0;
    int lockId = 0;
    int subChordLevel = 0;
    int randomVariation = 1;
    std::vector<int> variations; // the part's, in use
};

/** DMUS_EMBELLISHT bits. */
enum : int { kDmFill = 1, kDmBreak = 2, kDmIntro = 4, kDmEnd = 8, kDmMotif = 16 };

/** A style's pattern: the parts it plays, at which groove levels and for what. */
struct DmPattern {
    std::string name;
    DmTimeSig timeSig;
    int grooveBottom = 1;
    int grooveTop = 100;
    int embellishment = 0;
    int measures = 1;
    std::vector<DmPartRef> parts;
    // A motif's settings (mtfs): how it plays as a segment, as DmSegment's.
    int repeats = 0;
    int playStart = 0;
    int loopStart = 0;
    int loopEnd = 0;
    uint32_t resolution = 0;
};

/** A style (.sty) as readDmStyle reads it. */
struct DmStyle {
    std::string name;
    DmTimeSig timeSig;
    double tempo = 120;
    std::vector<DmPart> parts;
    std::vector<DmPattern> patterns;
    std::vector<DmBand> bands;
    std::vector<DmReference> chordMaps;

    /** The motif of that name, or null. */
    const DmPattern *motif(const std::string &name) const;
};

/** A command track's entry (DMUS_COMMANDT): groove, fill, intro, break, end, end and intro. */
struct DmCommand {
    int time = 0;
    int measure = 0;
    int beat = 0;
    int command = 0;
    int groove = 0;
    int grooveRange = 0;
};

/**
 * A chord, as its first subchord: semitones above its root (bit 0 the
 * root), and the scale's, from its root. Without a chord track:
 * C major 7 over the C major scale (docs/common/audio/directmusic.md).
 */
struct DmChord {
    int time = 0;
    uint32_t chordPattern = 0x891;
    uint32_t scalePattern = 0xab5ab5;
    int chordRoot = 0;
    int scaleRoot = 0;
};

/** A sequence track's MIDI event; a note's duration in ticks. */
struct DmSequenceEvent {
    int time = 0;
    int duration = 0;
    int channel = 0;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
};

/** A mute track's entry: from `time`, a channel's notes go to another, or to none (-1). */
struct DmMute {
    int time = 0;
    int channel = 0;
    int mapped = -1;
};

/** A segment (.sgt) as readDmSegment reads it: times in ticks. */
struct DmSegment {
    /** `repeats` for a segment that plays until it's stopped. */
    static constexpr int kEndless = -1;
    std::string name;
    int repeats = 0;
    int length = 0;
    int playStart = 0;
    int loopStart = 0;
    int loopEnd = 0;
    uint32_t resolution = 0; // where it starts if it isn't said (DMUS_SEGF_*)
    bool setsTempo = true;   // whether its tempos, and its style's, are heeded
    DmReference style;
    /** The style `style` names, once it's read. */
    std::shared_ptr<const DmStyle> loadedStyle;
    /** The style's motif this is, which then plays instead of what the commands ask for. */
    std::string motif;
    DmReference chordMap;
    std::vector<DmBand> bands;
    std::vector<DmCommand> commands;
    std::vector<std::pair<int, double>> tempos; // time, beats per minute
    std::vector<DmChord> chords;
    std::vector<DmSequenceEvent> sequence;
    std::vector<DmCurve> sequenceCurves;
    std::vector<std::pair<int, DmTimeSig>> timeSigs; // time, and the signature from it
    std::vector<DmMute> mutes;

    /** What holds at a tick. */
    ///@{
    DmTimeSig timeSigAt(double tick) const;
    const DmChord &chordAt(double tick) const;
    /** The last tempo set by then, else the style's; none if it has neither. */
    std::optional<double> tempoAt(double tick) const;
    ///@}
    /** The measure a tick is in: its first tick, and how many measures come before it. */
    std::pair<int, int> measureAt(double tick) const;
};

/** A MIDI file as a segment: a sequence, its program changes bands on General MIDI's instruments. */
DmSegment dmSegmentOf(const MidiSequence &midi);

/** A motif as a segment of its own, as IDirectMusicStyle::GetMotif makes one. The style has the motif. */
DmSegment dmMotifSegment(const std::shared_ptr<const DmStyle> &style, const std::string &motif);

/**
 * A style, segment or band file (a RIFF form of DMST, DMSG or DMBD).
 * @return An error if it isn't one, or (a segment) has no tracks.
 */
///@{
Error readDmStyle(const std::vector<uint8_t> &data, DmStyle &out);
Error readDmSegment(const std::vector<uint8_t> &data, DmSegment &out);
Error readDmBand(const std::vector<uint8_t> &data, DmBand &out);
///@}

/**
 * A music value to a MIDI key against a chord in a play mode
 * (DMUS_PLAYMODE flags), moved by octaves into 0-127; -1 if it isn't to
 * be played.
 */
int dmMusicToMidi(uint16_t musicValue, int playMode, const DmChord &chord);

/** Something that happened in a performance, for the program (DMUS_NOTIFICATION_PMSG). */
struct DmNotice {
    enum class Kind { kSegment, kPerformance, kMeasureBeat, kCommand, kChord };
    /** `option` for the kinds that have more than one. */
    enum : int { kStarted = 0, kEnded = 1, kAlmostEnded = 2, kLooped = 3, kAborted = 4 };
    enum : int { kMusicStarted = 0, kMusicStopped = 1 };
    enum : int { kGroove = 0, kEmbellishment = 1 };
    Kind kind = Kind::kSegment;
    int option = 0;
    double tick = 0;
    int beat = 0;         // in its measure (kMeasureBeat)
    uint32_t playing = 0; // DmPerformance::start's number; 0 for none
};

/**
 * Plays segments: composes their styles' patterns as they go, into a DLS
 * synthesizer, as a mixer stream (Mixer::playOutput). One primary segment
 * plays at a time, and any number of secondary ones over it. The clock is
 * the sound's: music time passes as sound is rendered, at the tempo there
 * is, whether anything plays or not. Thread-safe: read() runs on the
 * audio thread.
 */
class DmPerformance : public OutputStream {
public:
    /**
     * Reads a file the music names (a segment, style, band or DLS
     * collection, by its file name); false if there's none.
     */
    using Loader = std::function<bool(const std::string &file, std::vector<uint8_t> &out)>;
    /** The channels there are; an event for another is dropped. */
    static constexpr int kChannels = 256;

    /**
     * A performance at `rate` frames a second (the mixer's output rate),
     * its random choices seeded with `seed`.
     */
    DmPerformance(int rate, Loader loader, uint32_t seed = 1);
    /** What plays instruments with no DLS collection; without it they're silent. Set before anything plays. */
    void setInstruments(std::shared_ptr<const MidiInstruments> instruments) { _instruments = std::move(instruments); }

    /**
     * Starts a segment (by file name), at the next measure of the one
     * playing (now if none). Reads its files first: call from one thread.
     * @return An error if the segment or its style can't be read; a DLS
     *         collection that can't is left silent.
     */
    Error play(const std::string &segmentFile);
    /** Reads a segment's files ahead, so play() later has nothing to read. */
    Error prepare(const std::string &segmentFile);
    /**
     * A style's motif (a pattern marked as one) over the segment playing,
     * from now, with a band for its instruments (empty: none). Reads its
     * files first: call from the same thread as play(). Fails if no
     * segment is playing.
     */
    Error playMotif(const std::string &styleFile, const std::string &motif, const std::string &bandFile);

    /** Where a change falls in the primary segment's measures: at once, or its next grid, beat or measure. */
    enum class Boundary { kNow, kGrid, kBeat, kMeasure };
    /** How start() starts a segment. */
    struct Start {
        double tick = 0; // the earliest it may; the past is now
        Boundary boundary = Boundary::kNow;
        bool secondary = false;
        bool control = false; // a secondary one whose tempos and chords are everyone's
        bool queued = false;  // a primary one, once the one playing ends
    };
    /**
     * Starts a segment whose style and collections are read already. A
     * primary one takes the place of the one playing, and of any waiting
     * to start later than it.
     * @return Its number, for the rest of these.
     */
    uint32_t start(std::shared_ptr<const DmSegment> segment, const Start &how);
    /**
     * Stops one that start() started, or everything with 0, at a tick (the
     * past is now) moved on to a boundary.
     */
    void stop(uint32_t playing, double tick = 0, Boundary boundary = Boundary::kNow);
    /** Has whatever plays `from` play `to`, the same segment changed, from its next measure. */
    void replace(const std::shared_ptr<const DmSegment> &from, const std::shared_ptr<const DmSegment> &to);
    /** Where one is. */
    struct Position {
        bool waiting = false;   // to start
        double segmentTick = 0; // in the segment
        double beginning = 0;   // the tick its first tick falls on, or would
    };
    /** One's position; none once it's over. */
    std::optional<Position> position(uint32_t playing) const;
    /** The primary segment playing, 0 if none. */
    uint32_t primary() const;

    /** Music time now, in ticks from the start. */
    double tick() const;
    /** A tick moved on to the primary segment's next boundary (itself, if it's one). */
    double resolve(double tick, Boundary boundary) const;
    /** Seconds from now to a tick, by the tempos known of up to it, and back; negative for the past. */
    ///@{
    double secondsTo(double tick) const;
    double tickIn(double seconds) const;
    ///@}
    /** The tempo now, without the master tempo. */
    double tempo() const;
    /** A factor on every tempo. */
    void setMasterTempo(double factor);
    /** Added to every groove level commands ask for. */
    void setMasterGroove(int offset);

    /**
     * Events of the program's own, at a tick (the past is now): a MIDI
     * message on one of kChannels, a note of `duration` ticks, a tempo, a
     * curve (whose own time and channel don't count), a transposition.
     */
    ///@{
    void addMessage(double tick, int channel, int status, int data1, int data2);
    void addNote(double tick, int channel, int key, int velocity, int duration);
    void addTempo(double tick, double tempo);
    void addCurve(double tick, int channel, const DmCurve &curve);
    void addTranspose(double tick, int channel, int semitones);
    ///@}
    /**
     * Has a program change to `patch` (as DmInstrument's) choose this
     * instrument; null for the General MIDI one again.
     */
    void setPatch(uint32_t patch, std::shared_ptr<const DlsCollection> collection, const DlsInstrument *instrument);
    /** Which of kChannels the music's channel `channel` plays on; -1 for none. Each its own at first. */
    void mapChannel(uint32_t channel, int to);

    /** Whether notices are kept for takeNotices(), and how long before a segment's end kAlmostEnded comes. */
    void keepNotices(bool keep, double almostSeconds = 1);
    /** The notices since the last call, in order, each once its time has come. */
    std::vector<DmNotice> takeNotices();
    /** Whether takeNotices() has any. */
    bool hasNotices() const;

    /** Stops the music, and a segment waiting to start; notes fade by their release. */
    void stop() { stop(0); }
    /** Whether a primary segment is playing, or any waiting to start. */
    bool playing() const;
    /** The name of the primary segment playing ("" if none). */
    std::string current() const;
    /** The music's volume: 1 as composed, 0 silent (below 0 counts as 0). */
    void setVolume(float volume);

    /** Adds `frames` stereo frames at the performance's rate into `out` (interleaved, full scale +-1). */
    void render(float *out, int frames);
    /** The mixer's read: `frames` frames rendered and put into 16 bits (the performance runs at the output's rate). */
    void read(int16_t *out, int frames, int rate) override;

private:
    // In the order events of one tick take effect: a note let go before
    // the same key is struck again, and that after its channel is set.
    enum class Event : uint8_t { kNoteOff, kTempo, kBand, kTranspose, kController, kProgram, kBend, kNotice, kNoteOn };
    struct Timed {
        double tick = 0;
        Event event = Event::kNoteOff;
        uint32_t playing = 0;
        int channel = 0;
        int data1 = 0;
        int data2 = 0;
        double value = 0;
        std::shared_ptr<const DmBand> band = nullptr;
    };
    struct Playing {
        uint32_t id = 0;
        Start how;
        std::shared_ptr<const DmSegment> segment;
        double startTick = 0;
        double stopTick = 0;    // where it's to be stopped
        double segmentTick = 0; // where in the segment it's composed up to
        double composedTo = 0;  // and that as a performance tick
        // The part of a measure composed last: from which segment tick,
        // and as a performance tick.
        double windowFrom = 0;
        double windowStart = 0;
        int repeatsLeft = 0;
        // The pattern playing, and its measures left.
        const DmPattern *pattern = nullptr;
        int measuresLeft = 0;
        int groove = 1;
        size_t bandIndex = 0;
        std::array<bool, kChannels> channels{}; // played on
    };
    struct Patch {
        std::shared_ptr<const DlsCollection> collection;
        const DlsInstrument *instrument = nullptr;
    };
    struct Channel {
        uint32_t bank = 0;      // as selected, for the next program change
        int parameter = 0x3fff; // the registered parameter being set; 0x3fff none
        double bendRange = 2;   // semitones
    };

    Error load(const std::string &file, std::shared_ptr<const DmSegment> &out);
    std::shared_ptr<const DmStyle> style(const std::string &file);
    void readCollections(std::vector<DmBand> &bands);
    void warm(const DmSegment &segment) const;

    // The rest are called with _mutex held.
    void applyBand(const DmBand &band);
    void chooseInstrument(int channel, uint32_t patch, const std::shared_ptr<const DlsCollection> &collection);
    int channelOf(uint32_t channel) const;
    const Playing *primaryPlaying() const;
    double resolveHeld(double tick, Boundary boundary) const;
    double secondsToHeld(double tick) const;
    void begin(Playing playing);
    // Ends it, its notes let go and the rest of its events dropped if it's cut short.
    void end(size_t index, int option, bool cut);
    void bringUpToDate();
    bool compose(Playing &p);
    void composeSequence(Playing &p, double from, double to, double base);
    void composeNotices(const Playing &p, double from, double to, double base);
    void choosePattern(Playing &p, int measure);
    void addPattern(Playing &p, int measureInPattern, double start, double from, double to);
    int chooseVariation(const DmPattern &pattern, size_t part, bool anew, std::map<int, int> &locked);
    void addCurveEvents(const DmCurve &c, double start, int channel, uint32_t playing);
    void addNoteEvents(Playing &p, double tick, int channel, int key, int velocity, int duration);
    const DmChord &chordFor(const Playing &p, double tick) const;
    void add(Timed event);
    void sortEvents();
    void dispatch(const Timed &e);
    void control(int channel, int controller, int value);
    void notice(DmNotice::Kind kind, int option, uint32_t playing, int beat = 0);
    double ticksPerFrame() const;

    using VariationKey = std::pair<const DmPattern *, size_t>;
    int _rate;
    Loader _loader;
    std::shared_ptr<const MidiInstruments> _instruments;
    // What play() has read: its caller's thread's.
    std::map<std::string, std::shared_ptr<const DmSegment>> _segments;
    std::map<std::string, std::shared_ptr<const DmStyle>> _styles;
    std::map<std::string, std::shared_ptr<const DlsCollection>> _collections;

    mutable std::mutex _mutex;
    std::mt19937 _random;
    DlsSynth _synth;
    float _volume = 1;
    double _tempo = 120;
    double _masterTempo = 1;
    int _masterGroove = 0;
    uint32_t _lastId = 0;
    std::vector<Playing> _playing;
    std::vector<Playing> _waiting;
    double _performanceTick = 0;
    std::vector<Timed> _events;                     // kept sorted
    std::map<VariationKey, int> _variationState;    // each pattern part's last variation (for the in-order modes)
    std::map<VariationKey, int> _instanceVariation; // and the one it plays now
    std::map<uint32_t, Patch> _patches;
    std::set<std::shared_ptr<const DlsCollection>> _kept; // whose instruments channels have, or had
    std::map<uint32_t, int> _channelMap;
    std::array<Channel, kChannels> _channels;
    bool _keepNotices = false;
    double _almostSeconds = 1;
    std::vector<DmNotice> _notices;
};

} // namespace reluva::audio
