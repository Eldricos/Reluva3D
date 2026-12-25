// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Playing the cut scenes: a film's frames, how each comes on the screen,
// the opening's text, the sounds, the music's cues, and one scene after
// another.

#include "audio/fm_synth.h"
#include "audio/midi_synth.h"
#include "audio/mixer.h"
#include "common/events.h"
#include "common/headless_system.h"
#include "engines/jedi/formats/archives.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/film_player.h"
#include "engines/jedi/game/film_sounds.h"
#include "engines/jedi/game/scene_music.h"
#include "engines/jedi/game/text_crawl.h"
#include "engines/jedi/game/transition.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

int at(const std::vector<uint8_t> &pixels, int x, int y) {
    return pixels[size_t(y) * kScreenWidth + size_t(x)];
}

/** An archive on disk. */
LfdArchive openLfd(const std::filesystem::path &file, const std::vector<Packed> &files) {
    writeBytes(file, makeLfd(files));
    LfdArchive out;
    CHECK(!out.open(file));
    return out;
}

void testTransition(const std::filesystem::path &) {
    Screen screen;
    screen.colors.fill(30);
    FilmPicture next;
    next.colors.fill(60);
    std::ranges::fill(next.pixels, uint8_t(1));
    next.drawn = {{-5, 0, 160, 300}, {170, 0, 400, kScreenHeight}};
    const auto run = [&](Cut cut, const auto &look) {
        Screen now = screen;
        Transition transition(now.colors, next, cut);
        int steps = 0;
        for (; !transition.done(); ++steps)
            look(steps, transition.step(now), now);
        CHECK(now.colors == (cut.colors == 3 ? Colors{} : next.colors));
        return steps;
    };

    // Without a cut it is all there at once, but for where nothing was drawn.
    CHECK(run({}, [](int, bool changed, const Screen &now) {
              CHECK(changed && at(now.pixels, 159, 0) == 1 && at(now.pixels, 160, 0) == 0);
          }) == 1);
    // Colours that change at once do it halfway, with the picture there all along.
    CHECK(run({12, 1}, [](int step, bool changed, const Screen &now) {
              CHECK(changed == (step == 16) && now.colors[0] == (step < 16 ? 30 : 60));
              CHECK(at(now.pixels, step * 10, 99) == 0 || step == 32);
              CHECK(step == 0 || at(now.pixels, step * 10 - 1, 99) == 1);
          }) == 33);
    // Through black, the picture changing there and once more at the end.
    CHECK(run({2, 2}, [](int step, bool, const Screen &now) {
              CHECK(step != 4 || now.colors[0] == 15);
              CHECK(step != 8 || now.colors[0] == 0);
              CHECK(step != 12 || now.colors[0] == 30);
              CHECK(at(now.pixels, 5, 5) == (step < 8 ? 0 : 1));
          }) == 17);
    CHECK(run({1, 3}, [](int, bool, const Screen &) {}) == 2);
    CHECK(run({23, 4}, [](int step, bool, const Screen &now) {
              CHECK(now.colors[0] == 60 * (step * 8) / 256 && at(now.pixels, 5, 5) == 0);
          }) == 33);
    // From the middle out, to both sides, and up and down.
    CHECK(run({22, 5}, [](int step, bool, const Screen &now) {
              if (step != 16)
                  return;
              CHECK(at(now.pixels, 79, 100) == 0 && at(now.pixels, 80, 100) == 1 && at(now.pixels, 239, 100) == 1);
              CHECK(at(now.pixels, 160, 49) == 0 && at(now.pixels, 160, 50) == 1 && at(now.pixels, 160, 150) == 0);
          }) == 33);
    CHECK(run({21, 5}, [](int step, bool, const Screen &now) {
              CHECK(step != 16 || (at(now.pixels, 0, 50) == 1 && at(now.pixels, 0, 49) == 0));
          }) == 33);
    // A picture that slides in from the right shows its left part first.
    for (int x = 0; x < kScreenWidth; ++x)
        next.pixels[size_t(x)] = uint8_t(x / 10 + 1);
    run({4, 5}, [](int step, bool, const Screen &now) { CHECK(step != 1 || at(now.pixels, 310, 0) == 1); });
    run({13, 5}, [](int step, bool, const Screen &now) { CHECK(step != 1 || at(now.pixels, 310, 0) == 32); });
}

// What is left on the screen of the pictures before.
void testShowing(const std::filesystem::path &) {
    // Areas that overlap are one, but for one that reaches less than half
    // its size past the older one's left or top.
    Screen screen;
    screen.add({60, 10, 100, 50});
    screen.add({-20, 10, 70, 50});
    screen.add({200, 300, 210, 310}); // under the screen
    CHECK(screen.drawn.size() == 2 && screen.drawn[1].left == 0);
    screen.add({110, 10, 120, 50});
    CHECK(screen.drawn.size() == 3);
    screen.add({90, 40, 130, 80}); // a bit of the first's, and what comes of it of the others'
    CHECK(screen.drawn.size() == 1 && screen.drawn[0].left == 0 && screen.drawn[0].bottom == 80);

    FilmPicture picture;
    const auto show = [&](uint8_t color, std::vector<Area> drawn, Cut cut) {
        std::ranges::fill(picture.pixels, color);
        picture.drawn = std::move(drawn);
        for (Transition transition(screen.colors, picture, cut); !transition.done();)
            transition.step(screen);
    };
    screen = {};
    show(1, {}, {1, 1}); // all of it, but what the screen is taken to show is as before
    CHECK(at(screen.pixels, 319, 199) == 1 && at(screen.assumed, 0, 0) == 0 && !screen.compares);
    show(2, {{0, 0, 10, 1}}, {}); // the next is written whole
    CHECK(at(screen.pixels, 9, 0) == 2 && at(screen.pixels, 10, 0) == 1 && screen.compares);
    // From then on only what differs is, four at a time from every fourth, and one by one past them.
    std::ranges::fill(screen.pixels, uint8_t(9));
    std::ranges::fill(screen.assumed, uint8_t(3));
    screen.assumed[5] = screen.assumed[9] = 4;
    show(3, {{0, 0, 10, 1}}, {});
    CHECK(at(screen.pixels, 3, 0) == 9 && at(screen.pixels, 4, 0) == 3 && at(screen.pixels, 7, 0) == 3);
    CHECK(at(screen.pixels, 8, 0) == 9 && at(screen.pixels, 9, 0) == 3 && at(screen.assumed, 5, 0) == 3);

    // The cuts that open leave their picture's areas to the next one.
    show(5, {{100, 100, 110, 110}}, {12, 4});
    CHECK(screen.drawn.size() == 1 && at(screen.assumed, 0, 0) == 5);
    show(6, {}, {});
    CHECK(at(screen.pixels, 100, 100) == 6 && at(screen.pixels, 99, 100) == 5 && screen.drawn.empty());
}

void testFilmPlayer(const std::filesystem::path &tmp) {
    // Two pictures, the second in front till the third frame; an animation
    // of two frames going right, turned over; colours, a cue and a cut.
    const Bytes film = makeFilm(
        5, {{"v.VIEW", {{3, 1}, {18, 12, 4}}},
            {"back.DELT", {{3, 0}, {13, 1}, {6, 5}, {3, 2}, {6, 0}}},
            {"front.DELT", {{3, 0}, {13, 1}, {6, 1}}},
            {"walk.ANIM", {{3, 0}, {13, 1}, {4, 100, 50, 0, 0}, {5, 1, 0, 128, 0}, {8, 1, 0}, {3, 3}, {14, 1, 0}}},
            {"c.CUST", {{3, 1}, {9, 2}, {3, 3}, {9, -1}, {3, 4}, {9, 0}}},
            {"p.PLTT", {{3, 0}, {15}}},
            {"s.VOIC", {{3, 2}, {25, 1, 0, 0, 0}}}});
    // The walker's second frame has a pixel of its own at its left end.
    Bytes second = makeDelta(0, 0, 1, 1, 31);
    second.resize(second.size() - 2);
    second[4] = 9; // its right edge
    put16(second, {9 << 1, 1, 0});
    second.resize(second.size() + 9, 32);
    put16(second, {0});
    const std::vector<Packed> files = {{"f.FILM", film},
                                       {"back.DELT", makeDelta(0, 0, 4, 4, 10)},
                                       {"front.DELT", makeDelta(2, 0, 4, 4, 20)},
                                       {"walk.ANIM", makeAnimation({makeDelta(0, 0, 10, 1, 30), second})},
                                       {"p.PLTT", makeColors(7, {250, 128, 4})}};
    const LfdArchive archive = openLfd(tmp / "F.LFD", files);
    FilmPlayer player;
    CHECK(!player.open(archive, "f"));
    Colors shown;
    shown.fill(33);

    player.next(shown);
    const std::vector<uint8_t> &pixels = player.picture().pixels;
    CHECK(at(pixels, 0, 0) == 10 && at(pixels, 3, 0) == 20 && at(pixels, 100, 50) == 30 && !player.cut());
    // A film starts from black, and its colours follow.
    CHECK(player.picture().colors[0] == 0 && player.picture().colors[21] == 62 && player.picture().colors[23] == 1);
    CHECK(!player.cue() && player.sounds().empty());

    player.next(shown);
    CHECK(player.cut().picture == 12 && player.cut().colors == 4 && player.cue() == 2);
    CHECK(player.picture().colors == shown);
    // One and a half to the right a frame, in the animation's second frame.
    CHECK(at(pixels, 100, 50) == 0 && at(pixels, 101, 50) == 31 && at(pixels, 102, 50) == 32);

    player.next(shown);
    CHECK(at(pixels, 3, 0) == 10 && at(pixels, 103, 50) == 30 && at(pixels, 102, 50) == 0); // from the first again
    CHECK(player.sounds().size() == 1 && *player.sounds()[0].file == "s.VOIC" && !player.cue());

    player.next(shown);
    CHECK(at(pixels, 104, 50) == 32 && at(pixels, 113, 50) == 31 && player.cue() == 0);

    CHECK(!player.finished());
    player.next(shown);
    CHECK(player.finished() && !player.cue()); // a cue of 0 is none

    // The opening's text is held up a little more every frame, in 1/256ths of a row.
    const LfdArchive opening =
        openLfd(tmp / "T.LFD", {{"t.FILM", makeFilm(100, {{"textcraw.DELT", {{3, 0}, {13, 1}, {4, 0, -1000, 0, 0}}}})},
                                {"textcraw.DELT", makeDelta(0, 0, 298, 440, 0xff)}});
    const auto frames = [&](std::optional<int> lag, int count) {
        CHECK(!player.open(opening, "t", lag));
        for (int i = 0; i < count; ++i)
            player.next(shown);
        return player.picture().pixels;
    };
    CHECK(at(frames({}, 1), 100, 10) == 0 && frames(0, 1) != frames({}, 1) && frames(1, 2) == frames(0, 2));
    CHECK(frames(256, 100) != frames(0, 100));

    // One without all it names isn't played.
    for (size_t i = 0; i < files.size(); ++i) {
        std::vector<Packed> fewer = files;
        fewer.erase(fewer.begin() + int(i));
        CHECK(player.open(openLfd(tmp / "G.LFD", fewer), "f"));
    }
}

void testTextCrawl(const std::filesystem::path &) {
    Delta text;
    CHECK(!parseDelta(makeDelta(0, 0, 298, 440, 0xff), text));
    const TextCrawl crawl(text);
    std::vector<uint8_t> screen(size_t(kScreenWidth) * kScreenHeight, 1);
    crawl.draw(screen, 34);
    CHECK(std::ranges::all_of(screen, [](uint8_t p) { return p == 1; })); // still under the screen

    crawl.draw(screen, -1000);
    int first = 0;
    while (first < kScreenHeight && at(screen, 160, first) == 1)
        ++first;
    CHECK(first > 30 && first < 198 && at(screen, 160, 199) == 1);
    // It gets wider and brighter towards the front, on both sides of the middle.
    int before = 0;
    int bright = 0;
    for (int y = first; y < 199; ++y) {
        const auto row = screen.begin() + y * kScreenWidth;
        const auto wide = int(std::count_if(row, row + kScreenWidth, [](uint8_t p) { return p != 1; }));
        CHECK(wide >= before && at(screen, 160, y) >= bright);
        before = wide;
        bright = at(screen, 160, y);
    }
    CHECK(before == kScreenWidth && bright == 0xff && at(screen, 160, first) >= 0xe0);
    crawl.draw(screen, -100000);
}

void testFilmSounds(const std::filesystem::path &tmp) {
    constexpr int kRate = 10000;
    audio::Mixer mixer(kRate);
    const auto loudness = [&] {
        std::vector<int16_t> out(400);
        mixer.mix(out.data(), 200);
        return std::pair(std::abs(int(out[398])), std::abs(int(out[399])));
    };
    const LfdArchive scene = openLfd(tmp / "S.LFD", {{"a.VOIC", makeVoice(255)}, {"b.VOIC", makeVoice(255)}});
    const LfdArchive more = openLfd(tmp / "M.LFD", {{"c.VOIC", makeVoice(255)}});
    const auto parse = [](const Bytes &file) {
        Film film;
        CHECK(!parseFilm(file, film));
        return film;
    };
    const Film film =
        parse(makeFilm(9, {{"a.VOIC", {{3, 0}, {24, 2}}}, {"b.VOIC", {}}, {"c.VOIC", {{3, 0}, {24, 1}}}}));
    FilmSounds sounds(&mixer);
    CHECK(sounds.open(film, {&scene}));
    CHECK(!sounds.open(film, {&scene, &more}));
    const auto obey = [&](const std::string &file, int code, std::vector<int> values) {
        const Film::Command command{0, code, std::move(values)};
        sounds.obey({&file, &command});
    };

    // Whole in the middle is 11 sixteenths a side, and 16 on one.
    obey("a.VOIC", Film::kPlayPanned, {1, 0, 0, 0, 0, 0, 0});
    const auto [left, right] = loudness();
    CHECK(left == right && std::abs(left - 32512 * 11 / 16) < 200);
    obey("a.VOIC", Film::kPlayPanned, {0, 0, 0, 0, 127, 0, 0});
    CHECK(loudness().first < 200 && loudness().second > 32000);
    // Half as loud, and to nothing in half a second, a tenth of it at a time.
    obey("a.VOIC", Film::kPlayPanned, {0, 63, 0, 30, 64, 0, 0});
    CHECK(std::abs(loudness().first - 32512 * 6 / 16) < 200);
    sounds.advance(0.3);
    CHECK(loudness().first < 32512 * 4 / 16);
    sounds.advance(0.3);
    CHECK(loudness().first == 0);
    obey("a.VOIC", Film::kStop, {});
    // Played again, only the newest is set, but both are stopped.
    obey("a.VOIC", Film::kPlayPanned, {1, 0, 0, 0, 1, 0, 0});
    obey("a.VOIC", Film::kPlayPanned, {1, 0, 0, 0, 127, 0, 0});
    CHECK(loudness().first > 32000 && loudness().second > 32000);
    obey("a.VOIC", Film::kStop, {});
    CHECK(loudness().first == 0 && loudness().second == 0);

    // The end of the film stops all but those marked at its start, and the next film's end those.
    for (const char *name : {"a.VOIC", "b.VOIC", "c.VOIC"})
        obey(name, Film::kPlayAt, {1, 20, 0, 0});
    obey("c.VOIC", Film::kLasting, {1});
    obey("c.VOIC", Film::kPlayAt, {1, 0, 0, 0});
    CHECK(loudness().first > 0);
    obey("c.VOIC", Film::kStop, {});
    const Film quiet = parse(makeFilm(9, {}));
    sounds.close();
    CHECK(!sounds.open(quiet, {}) && loudness().first > 0);
    sounds.close();
    CHECK(loudness().first == 0);

    // The player's volume is for all of them, on top of their own.
    CHECK(!sounds.open(film, {&scene, &more}));
    sounds.setAllVolume(63);
    obey("a.VOIC", Film::kPlayPanned, {1, 0, 0, 0, 0, 0, 0});
    CHECK(std::abs(loudness().first - 32512 * 6 / 16) < 200);
    obey("a.VOIC", Film::kStop, {});
    sounds.setAllVolume(0);
    obey("a.VOIC", Film::kPlayPanned, {1, 0, 0, 0, 0, 0, 0});
    CHECK(loudness().first == 0);
}

// A measure of notes to a track, in four.
Bytes measures(int count) {
    Bytes track = {0, 0xc0, 0};
    for (int i = 0; i < count * 4; ++i)
        put(track, {0, 0x90, 60, 100, 0x83, 0x60, 0x80, 60, 0});
    return track;
}

void testSceneMusic(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB",
               makeGob({{"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\nCUE: one\n0 0 0 0\nCUE: one\nA 3 B 2\nCUE: one\nA 9 A 1\n"
                                                "CUE: two\nA 1 A 1\nCUE: two\n. 0 0 0\nCUE: two\nZ 0 0 0\n"
                                                "SEQUENCE: 2\nCUE: gone\nA 1 A 1\n")},
                        {"ONE.GMD", makeMusic({measures(4), measures(4)})},
                        {"TWO.GMD", makeMusic({measures(4)})}}));
    GameFiles files;
    CHECK(!files.open(tmp));
    audio::ImusePlayer player([](int rate) { return std::make_unique<audio::FMSynth>(rate); });
    const auto wait = [&](double seconds) {
        std::vector<int16_t> out(size_t(seconds * 8000) * 2);
        player.read(out.data(), int(out.size() / 2), 8000);
    };
    SceneMusic music(files, player);
    CHECK(!music.open());
    music.cue(1); // without a sequence
    CHECK(!player.playing());
    music.setSequence(1);
    CHECK(!player.playing());
    music.cue(1);
    CHECK(player.playing() && player.place().track == 1 && player.place().measure == 1);
    wait(2.1); // a measure is two seconds
    CHECK(player.place().measure == 2);
    music.setSequence(1);
    CHECK(player.playing());
    // Not there yet, so it goes there; once past the next cue's place it stays.
    music.cue(2);
    CHECK(player.place().track == 2 && player.place().measure == 2);
    music.cue(3);
    CHECK(player.place().track == 2 && player.place().measure == 2);
    music.cue(4);
    CHECK(player.playing() && player.place().track == 1 && player.place().measure == 1);
    music.cue(5);
    CHECK(player.playing());
    wait(2.2);
    CHECK(!player.playing());
    music.cue(0);
    music.cue(4);
    CHECK(player.playing());
    music.cue(6);
    CHECK(!player.playing());
    music.setSequence(2);
    music.cue(1);
    CHECK(!player.playing());
}

/** Counts the notes it's given. */
class CountingSynth : public audio::MidiSynth {
public:
    CountingSynth(int rate, int &notes) : MidiSynth(rate), _notes(notes) {}
    void render(float *, size_t, float) override {}

private:
    void noteOn(int, int, int) override { ++_notes; }
    void noteOff(int, int) override {}
    void channelChanged(int) override {}
    void releaseNotes(int) override {}
    void cutNotes(int) override {}
    int &_notes;
};

/** A player who presses keys at set times, and what they see and hear. */
class Watcher : public HeadlessSystem {
public:
    void listenTo(audio::Mixer *mixer) { _mixer = mixer; }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        if (!_mixer)
            return;
        std::vector<int16_t> out(size_t(ms) * size_t(audioRate()) / 1000 * 2);
        _mixer->mix(out.data(), int(out.size() / 2));
        for (const int16_t sample : out)
            loudest = std::max(loudest, std::abs(int(sample)));
    }
    void setPalette(const Color *colors, int, int) override { _red = colors[0].r; }
    void press(uint64_t when, const Event &event) { _events.emplace_back(when, event); }
    bool pollEvent(Event &event) override {
        if (_events.empty() || _events.front().first > getMillis())
            return false;
        event = _events.front().second;
        _events.pop_front();
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        if (seen.empty() || seen.back().second != screen.pixels[0])
            seen.emplace_back(getMillis(), screen.pixels[0]);
        if (reds.empty() || reds.back().second != _red)
            reds.emplace_back(getMillis(), _red);
    }

    /** Each picture's first pixel, and when it came. */
    std::vector<std::pair<uint64_t, int>> seen;
    /** The same of the first colour's red. */
    std::vector<std::pair<uint64_t, int>> reds;
    int loudest = 0;

private:
    std::deque<std::pair<uint64_t, Event>> _events;
    audio::Mixer *_mixer = nullptr;
    int _red = 0;
};

void testScenes(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    // Each scene is a colour, for ten frames.
    const auto scene = [&](const std::string &name, uint8_t color) {
        writeBytes(tmp / "LFD" / (name + ".LFD"),
                   makeLfd({{name + ".FILM", makeFilm(10, {{"p.DELT", {{3, 0}, {13, 1}}}})},
                            {"p.DELT", makeDelta(0, 0, 1, 1, color)}}));
    };
    scene("ONE", 1);
    scene("TWO", 2);
    scene("THREE", 3);
    writeBytes(tmp / "DARK.GOB", makeGob({{"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\n")}}));
    writeBytes(tmp / "CUTSCENE.LST",
               bytesOf("CUT 1.0\r\nCUTS 6\r\n10: one.lfd one 10 15 30 0 100\r\n15: gone.lfd gone 10 20 0 0 100\r\n"
                       "20: two.lfd two 20 0 30 0 100\r\n30: three.lfd three 1 0 0 0 100\r\n"
                       "40: gone.lfd gone 10 50 0 0 100\r\n50: gone.lfd gone 10 40 0 0 100\r\n"));
    GameFiles files;
    CHECK(!files.open(tmp));
    const auto play = [&](Watcher &system, int first) {
        CutScenes scenes(system, files, nullptr, {});
        CHECK(!scenes.open());
        return scenes.play(first);
    };
    using Seen = std::vector<int>;
    const auto colors = [](const Watcher &system) {
        Seen out;
        for (const auto &[time, color] : system.seen)
            out.push_back(color);
        return out;
    };

    // One after another, past one whose archive isn't there. Ten frames of
    // 13 ticks of the original's timer, 6.87 ms each, then one of 6.
    Watcher all;
    CHECK(play(all, 10));
    CHECK(colors(all) == Seen({1, 2}));
    CHECK(all.seen[0].first == 90 && all.seen[1].first == 934);
    CHECK(all.frames() == 20);

    const auto key = [](uint32_t code) {
        Event e;
        e.type = EventType::kKeyDown;
        e.key = code;
        return e;
    };
    Watcher skipping;
    skipping.press(300, key(key::kReturn));
    CHECK(play(skipping, 10));
    CHECK(colors(skipping) == Seen({1, 3}));
    Watcher hurrying;
    hurrying.press(300, key('a'));
    hurrying.press(300, key(key::kSpace));
    CHECK(play(hurrying, 10));
    CHECK(colors(hurrying) == Seen({1, 2}) && hurrying.seen[1].first < 450);
    Watcher clicking;
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kRight;
    clicking.press(300, click);
    CHECK(play(clicking, 20));
    CHECK(colors(clicking) == Seen({2, 3}));
    Watcher leaving;
    Event quit;
    quit.type = EventType::kQuit;
    leaving.press(300, quit);
    CHECK(!play(leaving, 10));
    CHECK(colors(leaving) == Seen({1}));
    // Two that aren't there and follow each other don't go on for ever.
    Watcher nothing;
    CHECK(play(nothing, 40));
    CHECK(nothing.frames() == 0);
    CHECK(play(nothing, 99));
}

// A scene as a whole: a sound, the music's cue, and a cut that comes from
// black, which is seen for one picture of the display.
void testWholeScene(const std::filesystem::path &tmp) {
    makeDarkForces(tmp);
    writeBytes(tmp / "LFD" / "ONE.LFD", makeLfd({{"one.FILM", makeFilm(20, {{"v.VIEW", {{3, 9}, {18, 1, 4}}},
                                                                            {"p.PLTT", {{3, 0}, {15}}},
                                                                            {"c.CUST", {{3, 1}, {9, 1}}},
                                                                            {"a.VOIC", {{3, 2}, {25, 1, 0, 0, 0}}}})},
                                                 {"p.PLTT", makeColors(0, {252, 0, 0})},
                                                 {"a.VOIC", makeVoice(255)}}));
    writeBytes(tmp / "DARK.GOB", makeGob({{"CUTMUSE.TXT", bytesOf("SEQUENCE: 1\nCUE: one\nA 1 A 1\n")},
                                          {"ONE.GMD", makeMusic({measures(4)})}}));
    writeBytes(tmp / "CUTSCENE.LST", bytesOf("CUT 1.0\r\nCUTS 1\r\n10: one.lfd one 10 0 0 1 100\r\n"));
    GameFiles files;
    CHECK(!files.open(tmp));
    Watcher system;
    audio::Mixer mixer(system.audioRate());
    system.listenTo(&mixer);
    int notes = 0;
    CutScenes scenes(system, files, &mixer, [&](int rate) { return std::make_unique<CountingSynth>(rate, notes); });
    CHECK(!scenes.open() && scenes.play(10));
    // Two notes a second, for as long as the 18 frames left after the cue's.
    CHECK(notes == 4 && system.loudest > 20000);
    CHECK(system.reds.size() == 3 && system.reds[1].second == 0 && system.reds[2].second == 255);
    const uint64_t black = system.reds[2].first - system.reds[1].first;
    CHECK(black >= 14 && black <= 20);
}

} // namespace

static const test::Suite kSuite("jedi.unit.cut_scenes", {{"transitions", testTransition},
                                                         {"what stays", testShowing},
                                                         {"film", testFilmPlayer},
                                                         {"text crawl", testTextCrawl},
                                                         {"sounds", testFilmSounds},
                                                         {"music", testSceneMusic},
                                                         {"one after another", testScenes},
                                                         {"a whole scene", testWholeScene}});
