// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "engines/director/formats/movie.h"
#include "engines/director/formats/transition.h"
#include "engines/director/stage/film.h"
#include "engines/director/stage/painter.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::director {

/** Goes along with a score as it is played: its scripts. Any of these may call the player's go() or stop(). */
class ScoreListener {
public:
    virtual ~ScoreListener() = default;
    /** The frame is about to be drawn for the first time. */
    virtual void frameBegins() = 0;
    /** It was entered: as it is first drawn, or at once if go() entered it. */
    virtual void frameEntered() = 0;
    /** Its time is over. The next one follows, unless go() was called. */
    virtual void frameEnds() = 0;
};

/** A channel's sprite as it is now, with what scripts changed. */
struct LiveSprite {
    Sprite sprite;
    bool visible = true;
    /** What entered() was when its span began: another number, another span. */
    uint64_t began = 0;
};

/**
 * Plays a movie's score on its stage (docs/engines/director/systems/stage.md).
 * The caller has the clock, in milliseconds, and calls goOn() often.
 */
class ScorePlayer {
public:
    /** Opens a movie with the casts it links. Its films are looked for in `films`. */
    Error open(const std::filesystem::path &movie, const std::filesystem::path &films);
    /** Plays on this mixer, which has to outlive the player; null for silence. Before start(). */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }

    /** Its scripts, which have to outlive the player; null for none. Before start(). */
    void setListener(ScoreListener *listener) { _listener = listener; }

    /** Puts one member in another's place in a channel of the score. Before start(). */
    void correct(int channel, MemberRef what, MemberRef with) { _movie.score().replace(channel, what, with); }

    /** Enters frame 1. */
    void start(uint64_t now);
    /** Goes on to a time. */
    void goOn(uint64_t now);
    /** Stops its sounds and films, for good: before its mixer goes. */
    void stop();
    /** What the next frame is, in place of the one that follows. */
    void goTo(int frame) { _next = frame; }
    /**
     * Enters a frame at once, the one it is in too, or any in place of start(). It is drawn as goOn() or
     * updateStage() next comes. One that isn't there ends the score.
     */
    void go(int frame, uint64_t now);
    /** Draws the stage as it is now, and has each film loop go on by a frame. */
    void updateStage(uint64_t now);

    const Movie &movie() const { return _movie; }
    /** The frame it is in, from 1; and how many it has entered, one gone to again among them. */
    ///@{
    int frame() const { return _frame; }
    uint64_t entered() const { return _entered; }
    ///@}
    /** Whether the last frame is over. It stays on the stage. */
    bool ended() const { return _ended; }
    /** The frame of a label, in any case; nothing if there's none. */
    std::optional<int> labelled(const std::string &label) const;

    /** For scripts: the channels' sprites, from channel 1. Changes are seen when the stage is next drawn. */
    ///@{
    int channels() const { return int(_channels.size()); }
    /** Null if there's no such channel. */
    const LiveSprite *sprite(int channel) const;
    /** These hold until the sprite's span is over. The new member has its own size. */
    ///@{
    void setMember(int channel, MemberRef what, uint64_t now);
    void setX(int channel, int x);
    void setY(int channel, int y);
    ///@}
    /** Whether it is drawn. Stays with the channel, whatever comes into it. */
    void setVisible(int channel, bool visible);
    /** Whether the channel's sprite is seen at a point: with Matte, only where its picture is. */
    bool isAt(int channel, int x, int y);
    /** When the frame's own script began, as LiveSprite::began. */
    uint64_t scriptBegan() const { return _scriptBegan; }
    ///@}
    /** For scripts: what the members show, until the movie is closed. */
    Painter &painter() { return *_painter; }

    /** For scripts: sound channels 1 and 2; nothing happens to another. */
    ///@{
    /** Plays a member. The score's own sounds aren't heard in the channel until releaseSound(). */
    void puppetSound(int channel, MemberRef what, uint64_t now);
    void stopSound(int channel);
    void releaseSound(int channel);
    bool soundBusy(int channel, uint64_t now) const;
    ///@}

    /** The stage, kRGBA32. It changes only as goOn() and updateStage() do. */
    const Surface &screen() const { return _screen; }
    /** How often it was drawn. */
    uint64_t drawn() const { return _drawn; }
    /** What it couldn't do since the last call, each thing once. */
    std::vector<std::string> takeReports();

private:
    // A channel of the score as it goes on from frame to frame.
    struct Channel {
        LiveSprite live;
        MemberRef scored; // the score's own member, whatever a script put there
        // What a script changed, and the score doesn't.
        bool ownMember = false;
        bool ownX = false;
        bool ownY = false;

        MemberRef playing; // what the film and the loop's frame are of
        std::unique_ptr<Film> film;
        size_t loopFrame = 0;
    };
    struct SoundChannel {
        MemberRef what;
        audio::SoundHandle playing = audio::kNoSound;
        uint64_t ends = 0;
        bool puppet = false;
    };

    const Frame &current() const { return _movie.score().frames()[size_t(_frame) - 1]; }
    void enter(int frame, uint64_t now);
    void show(uint64_t now);
    void enterChannels(uint64_t now);
    void followMember(Channel &channel, uint64_t now);
    void enterSounds(uint64_t now);
    void play(SoundChannel &channel, MemberRef what, uint64_t now);
    void silence(SoundChannel &channel);
    void beginTransition();
    void draw();
    // Puts the stage on the screen, with as much of a transition as its time says.
    void compose(uint64_t now, bool changed);
    uint64_t gone(uint64_t now) const { return now > _enteredAt ? now - _enteredAt : 0; }
    Channel *channel(int number);
    bool isOver(uint64_t now) const;
    void report(const std::string &text);

    Movie _movie;
    std::filesystem::path _films;
    std::unique_ptr<Painter> _painter;
    audio::Mixer *_mixer = nullptr;
    ScoreListener *_listener = nullptr;
    std::vector<Channel> _channels;
    SoundChannel _sounds[2];

    int _frame = 0;
    int _next = 0; // 0 for the one that follows
    uint64_t _entered = 0;
    uint64_t _enteredAt = 0;
    std::optional<uint64_t> _due; // when the next frame is to be entered, as the last one ends
    uint64_t _scriptBegan = 0;
    int _tempo = 15; // until a frame sets one (0x43b4d3)
    bool _ended = false;
    bool _fresh = false; // entered, and not yet drawn
    bool _told = false;  // the listener was told that it was entered

    Surface _stage;  // the frame, all of it
    Surface _before; // what a transition began with
    Surface _screen;
    Transition _transition; // of no milliseconds when there's none
    int _step = 0;
    uint64_t _drawn = 0;

    std::set<std::string> _reported;
    std::vector<std::string> _reports;
};

} // namespace reluva::director
