// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A scene's animations played over time, and its sequences run
// (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a scene,
// Running a sequence).

#include "engines/scoobydoo/game/scene_player.h"

#include <algorithm>
#include <utility>

namespace reluva::scoobydoo {

namespace {

// How often the game's idle timer ticks (0x42fb4d).
constexpr uint32_t kFidgetEvery = 5000;
// The ticks that fidget before one for an idle line or sequence (0x42ff46).
constexpr uint32_t kFidgetTicks = 4;
// The longest the players move on at once while a sequence runs, so its
// next step starts close to when the last ended.
constexpr uint32_t kSlice = 10;
// How long each of a line's lip values lasts, in milliseconds (0x4116d0).
constexpr uint32_t kLipsStep = 40;
// What a whole-screen animation is drawn at: in front of everything.
constexpr uint16_t kOverlayDepth = 0xffff;
constexpr int kScreenW = 640;
// The Snack box's parts: the count shown, and a Snack taken out, the count hidden (0x442a97, 0x44292d).
constexpr uint16_t kCountMark = 231;
constexpr uint16_t kSnackOutMark = 232;
// The places the toolbar's poster and diary open: the Suspects and Clues
// board, and the diary with its map (the stage's 0x40364a, 0x403690).
constexpr uint32_t kSuspectsAndCluesPlace = 10;
constexpr uint32_t kDiaryPlace = 11;
constexpr uint32_t kMainMenuPlace = 8;
// The save's: a clue not yet looked at, and the six clues found, from 67
// (formats/sav.md).
constexpr uint32_t kNewClueFlag = 66;
constexpr uint32_t kFirstClueFlag = 67;
constexpr uint32_t kClues = 6;
// The van's parts: standing, starting with its horn then driving, and braking (0x444d53, 0x4452c2,
// 0x444c68).
constexpr uint16_t kVanStandingMark = 226;
constexpr uint16_t kVanStartingMark = 227;
constexpr uint16_t kVanBrakingMark = 229;
// Items the toolbar puts together (0x401ec0).
constexpr uint32_t kHalfScarab = 0;
constexpr uint32_t kWholeScarab = 1;
constexpr uint32_t kCharcoal = 2;
constexpr uint32_t kPapyrus = 5;
constexpr uint32_t kCharcoalPapyrus = 6;
// Scooby, the one character the game makes wait for a cue (0x4359be).
constexpr uint16_t kScooby = 1;
// Scrappy, on the toolbar, who says what each thing is in help mode (0x440000).
constexpr uint16_t kScrappy = 0;
// Shaggy, who, with Scooby, takes a Scooby Snack (0x43fa7b).
constexpr uint16_t kShaggy = 4;
// The part Scooby and Shaggy eat a Snack in (0x43fadf).
constexpr uint16_t kSnackMark = 199;
// The cue in Scooby's standing loop where he may start a line or a part (0x42f810).
constexpr uint16_t kReadyCue = 1;
// The cue that ends a part (0x4418a0), and the one that lets a sequence go on while it plays (0x441820).
constexpr uint16_t kEndCue = 0;
constexpr uint16_t kGoOnCue = 2;
// Scooby's parts that start at once, not at his next cue (0x42f6ef).
constexpr uint16_t kScoobyAtOnce[] = {26, 27, 28, 29, 32, 33, 65, 66, 67, 72, 73, 74, 75, 234, 236, 238, 240};

// A Sequence's steps (systems/scripts.md, Sequences).
enum Step : uint16_t {
    kSpeaker = 0,
    kLine = 1,
    kActor = 2,
    kPart = 3,
    kFilm = 4,
    kWholeScreen = 5,
    kObject = 6, // a scene's animating object, which the step after it has play a part (0x440740)
    kGive = 7,
    kTake = 8,
    kGoTo = 9,
    kSnacksShown = 10, // the toolbar's Scooby Snacks count drawn again (0x402270)
    kClueGiven = 11,   // the mystery's next clue (0x438230, 0x401a60)
    kDiaryShown = 12,  // flag 4 set, the first time, and the toolbar drawn again (0x402140)
    kShow = 13,        // a picture or an animating object shown (0x4407fd, 0x437f30)
    kHide = 14,
    kMusicOn = 15,  // the scene's music, looping, again (0x440d84, 0x43cc30)
    kMusicOff = 16, // (0x440d94, 0x43cc50)
    kAddIdle = 17,  // a sequence the idle timer may play, added to the scene's own (0x44084c, 0x438320)
    kDropIdle = 18, // (0x440872, 0x438420)
    kNoIdles = 19,  // the scene's own idle sequences emptied (0x440898, 0x438490)
    kVariable = 29,
    kVariableValue = 30,
    kFlag = 31,
    kFlagValue = 32,
    kWait = 33,
    kWaitFor = 34,
};

} // namespace

Error ScenePlayer::open(const ScriptFile &scripts, size_t index, uint32_t seed) {
    _scripts = &scripts;
    _players.clear();
    _playing.clear();
    _animations.clear();
    _steps.clear();
    _step = 0;
    _busy.clear();
    _saidOn.clear();
    _speaking = _waiting = 0;
    _talker = _lipsPlayer = -1;
    _waitForAll = false;
    _held.reset();
    _overlayPlayer.reset();
    _overlay.reset();
    _notes.clear();
    _lines.clear();
    _film.reset();
    _filmTime = _filmLeft = 0;
    _films.clear();
    _goTo.reset();
    _toMenuIn.reset();
    _leavingTo.reset();
    _random.seed(seed);
    _sinceFidget = 0;
    _idleTicks = _idlesPlayed = 0;
    _heldIdle.reset();
    _clock = 0;
    _musicChanges.clear();
    if (Error e = readSceneLayout(scripts, index, _layout))
        return e;
    setMusic(_layout.music);
    // The wrong-item lines start at one drawn as the scene is read (0x436598).
    _nextWrongItem = _layout.wrongItemLines.empty() ? 0 : draw(0, uint32_t(_layout.wrongItemLines.size() - 1));
    _wrongItemWaits = false;
    _helping = _snackHeld = false;
    _camp = scripts.classOf(index).name == "GameCenterScene";
    // The stage makes these two places' scenes with their own Snack count (0x4557a0, 0x45d1a0).
    const std::string &entry = scripts.entries()[index].name;
    if (entry == "thePyramidEntranceScene")
        _snacksNeeded = 18;
    else if (entry.starts_with("theSphinxRear"))
        _snacksNeeded = 20;
    else
        _snacksNeeded = -1;
    if (readNoSnackLines(scripts, _noSnackLines))
        _noSnackLines.clear();
    FrightChances chances{};
    _frightChances.reset();
    if (!readFrightChances(scripts, chances))
        _frightChances = chances;
    _mainMenuSound.reset();
    (void)readMainMenuSound(scripts, _mainMenuSound);
    _hidden.assign(_layout.actors.size(), false);
    const auto start = [&](const SceneActor &a) -> Error {
        ScriptAnimation &animation = _animations.emplace_back();
        if (Error e = scripts.readAnimation(size_t(a.animation), animation))
            return e;
        _playing.push_back(&a);
        return _players.emplace_back(animation).play(a.mark);
    };
    for (const SceneActor &a : _layout.actors)
        if (a.animation >= 0)
            if (Error e = start(a))
                return e;
    _scenePlayers = _players.size();
    // Scrappy, among them, says his lines there as the gang say theirs (0x440000).
    if (_layout.toolbar)
        for (const SceneActor &a : _layout.toolbar->animations)
            if (Error e = start(a))
                return e;
    // The game makes each scene afresh as the gang go there, and its toolbar down and filled (0x4027c0,
    // 0x445171, 0x401cd6).
    _toolbarX = _layout.toolbar ? _layout.toolbar->downX : 0;
    _sliding = _braking = false;
    _sinceStep = 0;
    _onceUp = OnceUp::kNothing;
    refillToolbar();
    // Each character's first fidget is part 3 (0x42edf8).
    _nextIdle.assign(_players.size(), kFirstIdleMark);
    _nextClick.assign(_layout.actors.size(), 0);
    return {};
}

Error ScenePlayer::run(size_t index, LineInfo lineInfo, FilmLength filmLength) {
    if (!_scripts)
        return Error::fail("No scene is open");
    std::vector<SequenceStep> steps;
    if (Error e = readSequence(*_scripts, index, steps))
        return e;
    _steps = std::move(steps);
    _step = 0;
    _lineInfo = std::move(lineInfo);
    _filmLength = std::move(filmLength);
    stopLips();
    _speaker = 0;
    _actor = -1;
    _busy.clear();
    _saidOn.clear();
    _speaking = _waiting = 0;
    _waitForAll = false;
    _held.reset();
    note("runs " + _scripts->entries()[index].name);
    step();
    return {};
}

int ScenePlayer::personPlayer(uint16_t person) const {
    for (size_t i = 0; i < _players.size(); ++i)
        if (_playing[i]->character && _playing[i]->person == person)
            return int(i);
    return -1;
}

void ScenePlayer::note(std::string text) {
    const uint32_t tenths = _clock / 100;
    _notes.push_back(std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " s: " + std::move(text));
}

std::vector<std::string> ScenePlayer::takeNotes() {
    std::vector<std::string> out;
    out.swap(_notes);
    return out;
}

std::optional<uint32_t> ScenePlayer::takePlace() {
    std::optional<uint32_t> out;
    out.swap(_goTo);
    return out;
}

// The stage keeps the music it last asked for, and the same music asked
// for again plays on as it was (0x43cb90).
void ScenePlayer::setMusic(const std::optional<ResourceRef> &music) {
    const bool same = _music.has_value() == music.has_value() &&
                      (!_music || (_music->index == music->index && _music->file == music->file));
    if (same)
        return;
    _music = music;
    _musicChanges.push_back({_music, _clock});
}

std::vector<SceneMusic> ScenePlayer::takeMusic() {
    std::vector<SceneMusic> out;
    out.swap(_musicChanges);
    return out;
}

std::vector<SceneFilm> ScenePlayer::takeFilms() {
    std::vector<SceneFilm> out;
    out.swap(_films);
    return out;
}

void ScenePlayer::playFilm(const ResourceRef &film) {
    _films.push_back({film, _clock});
    note("plays film " + std::to_string(film.index) + " in file " + std::to_string(film.file));
    _filmTime = 0;
    _filmLeft = _filmLength ? _filmLength(film) : 0;
    if (_filmLeft > 0)
        _film = film;
    else
        _film.reset();
}

std::vector<SceneLine> ScenePlayer::takeLines() {
    std::vector<SceneLine> out;
    out.swap(_lines);
    return out;
}

void ScenePlayer::step() {
    while (_step < _steps.size()) {
        // A film or a whole-screen animation holds the steps after it until
        // it ends (0x440f3b, 0x4406f7).
        if (_film || (_overlayPlayer && !_overlayPlayer->finished()))
            return;
        // The wait is for every line and part asked since, each told done by
        // its character (0x440612, 0x440320).
        if (_waitForAll) {
            if (_speaking > 0 || !_busy.empty() || _held)
                return;
            _waitForAll = false;
        }
        if (_waiting > 0)
            return;
        const SequenceStep &s = _steps[_step++];
        switch (s.op) {
        case kSpeaker:
            _speaker = s.value;
            break;
        case kLine:
            if (waitsForCue(personPlayer(_speaker))) {
                _held = s;
                break;
            }
            startLine(s, _speaker, true);
            break;
        case kActor:
            _actor = personPlayer(s.value);
            if (_actor < 0)
                note("person " + std::to_string(s.value) + " isn't here");
            break;
        case kPart:
            if (_actor < 0)
                break;
            if (waitsForCue(_actor) &&
                std::find(std::begin(kScoobyAtOnce), std::end(kScoobyAtOnce), s.value) == std::end(kScoobyAtOnce)) {
                _held = s;
                break;
            }
            startPart(size_t(_actor), s.value);
            break;
        case kFilm:
            playFilm({s.value, s.extra});
            break;
        case kWholeScreen: {
            const int entry = _scripts->entryNamed(s.entry);
            auto animation = std::make_unique<ScriptAnimation>();
            if (entry < 0 || _scripts->readAnimation(size_t(entry), *animation)) {
                note("no animation " + std::to_string(s.entry));
                break;
            }
            _overlayPlayer.reset();
            _overlay = std::move(animation);
            _overlayPlayer = std::make_unique<AnimationPlayer>(*_overlay);
            (void)_overlayPlayer->play(0);
            note("plays " + _overlay->name);
            break;
        }
        case kGive:
        case kTake:
            note(std::string(s.op == kGive ? "gives" : "takes") + " item " + std::to_string(s.value));
            if (s.op == kGive) {
                giveItem(s.value);
            } else {
                // Taken, the toolbar is filled again at once, up or down (0x4020c0).
                setItem(s.value, false);
                refillToolbar();
            }
            break;
        case kGoTo:
            note("goes to place " + std::to_string(s.value));
            _goTo = s.value;
            break;
        case kSnacksShown:
            note("shows the Scooby Snacks again");
            onceUp(OnceUp::kHideCount);
            break;
        // The first of the clues' flags not yet set, unless all six are,
        // and the board's "a clue not yet looked at" (0x438230, 0x401a60).
        case kClueGiven: {
            note("gives the next clue");
            uint32_t clue = kFirstClueFlag;
            while (clue < kFirstClueFlag + kClues && flag(clue))
                ++clue;
            if (clue < kFirstClueFlag + kClues) {
                setFlag(clue, true);
                note("flag " + std::to_string(clue) + " = 1");
            }
            setFlag(kNewClueFlag, true);
            note("flag " + std::to_string(kNewClueFlag) + " = 1");
            break;
        }
        case kDiaryShown:
            if (!flag(4)) {
                setFlag(4, true);
                note("flag 4 = 1");
                onceUp(OnceUp::kRefill);
            }
            break;
        case kShow:
        case kHide:
            // A picture first, then an animating object (0x437f30).
            if (const int i = numbered(s.value); i >= 0)
                _hidden[size_t(i)] = s.op == kHide;
            else
                note("no object " + std::to_string(s.value));
            break;
        case kObject: {
            const int i = numbered(s.value, true);
            if (_step >= _steps.size() || _steps[_step].op != kPart)
                break;
            const uint16_t mark = _steps[_step++].value;
            const int player = i < 0 ? -1 : playerOf(size_t(i));
            if (player < 0 || _players[size_t(player)].play(mark))
                note("object " + std::to_string(s.value) + " has no part " + std::to_string(mark));
            break;
        }
        // From its start, looping, or stopped; the music kept stays the
        // scene's (0x43cc30, 0x43cc50).
        case kMusicOn:
            if (_music) {
                _musicChanges.push_back({_music, _clock});
                note("plays the music again");
            }
            break;
        case kMusicOff:
            if (_music) {
                _musicChanges.push_back({std::nullopt, _clock});
                note("stops the music");
            }
            break;
        case kAddIdle:
            _layout.idleSequences.push_back(s.value);
            break;
        case kDropIdle:
            if (auto at = std::find(_layout.idleSequences.begin(), _layout.idleSequences.end(), s.value);
                at != _layout.idleSequences.end())
                _layout.idleSequences.erase(at);
            break;
        case kNoIdles:
            _layout.idleSequences.clear();
            break;
        case kVariable:
        case kFlag:
            // Its value is the next step's.
            if (_step < _steps.size() && _steps[_step].op == (s.op == kVariable ? kVariableValue : kFlagValue)) {
                const SequenceStep &value = _steps[_step++];
                note(std::string(s.op == kVariable ? "variable " : "flag ") + std::to_string(s.value) + " = " +
                     std::to_string(value.value));
                if (s.op == kFlag)
                    setFlag(s.value, value.value != 0);
                else
                    setVariable(s.value, int32_t(value.value));
            }
            break;
        case kWait:
            _waitForAll = true;
            break;
        case kWaitFor:
            _waiting = s.value;
            break;
        default:
            note("step " + std::to_string(s.op) + " " + std::to_string(s.value) + " not known");
            break;
        }
    }
}

int ScenePlayer::numbered(uint32_t number, bool animated) const {
    for (const bool animation : {false, true}) {
        if (animated && !animation)
            continue;
        for (size_t i = 0; i < _layout.actors.size(); ++i) {
            const SceneActor &a = _layout.actors[i];
            if (a.numbered && a.number == number && (a.animation >= 0) == animation)
                return int(i);
        }
    }
    return -1;
}

int ScenePlayer::playerOf(size_t actor) const {
    for (size_t i = 0; i < _playing.size(); ++i)
        if (_playing[i] == &_layout.actors[actor])
            return int(i);
    return -1;
}

bool ScenePlayer::waitsForCue(int player) const {
    // None of his parts waits on a frame, and the talking parts end with the line, so he always
    // comes back to standing and its cue.
    return player >= 0 && _playing[size_t(player)]->person == kScooby;
}

void ScenePlayer::done(size_t player) {
    _busy.erase(std::remove(_busy.begin(), _busy.end(), player), _busy.end());
}

void ScenePlayer::startLine(const SequenceStep &s, uint16_t speaker, bool waited, uint16_t talking) {
    const LineInfo &info = _lineInfo ? _lineInfo : _sceneLineInfo;
    LineSound sound = info ? info({s.value, s.extra}) : LineSound{};
    // Each character has a voice of their own, and a new line ends only the speaker's own last one
    // (0x441794): another's goes on to its end, as Ishmael's in the credits under Scooby's.
    const int talker = personPlayer(speaker);
    if (_talker >= 0 && _speaking > 0 && _talker != talker)
        _saidOn.emplace_back(size_t(_talker), _speaking);
    if (talker >= 0)
        std::erase_if(_saidOn, [&](const auto &on) { return on.first == size_t(talker); });
    _speaking = sound.milliseconds;
    _lips = std::move(sound.lips);
    stopLips();
    _lineSpeaker = speaker;
    _lipsPlayer = _talker = talker;
    if (_lipsPlayer >= 0 && (_playing[size_t(_lipsPlayer)]->lips.empty() || _speaking == 0))
        _lipsPlayer = -1;
    // The mouth starts shut, then may open a shape each tick (0x441c70).
    _lineClock = _sinceLips = 0;
    _lipShape = 0;
    if (_talker >= 0) {
        // The line takes the place of whatever the speaker was asked to do, which is then done with,
        // and they talk through it whatever they were playing (0x4416e9, 0x441728).
        done(size_t(_talker));
        AnimationPlayer &p = _players[size_t(_talker)];
        if (_speaking == 0 || p.play(talking))
            (void)p.play(kStandingMark);
        if (_speaking == 0)
            _talker = -1;
        else if (waited)
            _busy.push_back(size_t(_talker));
    }
    if (_lipsPlayer >= 0)
        moveLips();
    _lines.push_back({{s.value, s.extra}, speaker, _clock});
    note("person " + std::to_string(speaker) + " says line " + std::to_string(s.value) + " in file " +
         std::to_string(s.extra));
}

void ScenePlayer::startHeld(size_t scooby) {
    const SequenceStep s = *_held;
    _held.reset();
    if (s.op == kLine)
        startLine(s, kScooby, true);
    else
        startPart(scooby, s.value);
}

void ScenePlayer::startPart(size_t actor, uint16_t mark) {
    // As a line does, a part takes the place of what the actor was asked before (0x441a3c).
    done(actor);
    if (_players[actor].play(mark)) {
        note(_playing[actor]->from + " has no part " + std::to_string(mark));
        (void)_players[actor].play(kStandingMark);
    } else {
        _busy.push_back(actor);
    }
}

void ScenePlayer::escape() {
    if (_toMenuIn)
        goToMenu();
    else
        _helping = false;
}

void ScenePlayer::goToMenu() {
    _toMenuIn.reset();
    note("goes to place " + std::to_string(kMainMenuPlace));
    _goTo = kMainMenuPlace;
}

void ScenePlayer::advance(uint32_t ms) {
    while (ms > 0) {
        uint32_t slice = std::min(ms, kFidgetEvery - _sinceFidget);
        if (running() || _lipsPlayer >= 0 || _film)
            slice = std::min(slice, kSlice);
        if (_toMenuIn) {
            slice = std::min(slice, *_toMenuIn);
            *_toMenuIn -= slice;
            if (*_toMenuIn == 0)
                goToMenu();
        }
        const int scooby = personPlayer(kScooby);
        for (size_t i = 0; i < _players.size(); ++i) {
            AnimationPlayer &p = _players[i];
            p.advance(slice);
            const std::vector<uint16_t> cues = p.takeCues();
            const bool ready = std::find(cues.begin(), cues.end(), kReadyCue) != cues.end();
            if (_held && int(i) == scooby && (ready || !waitsForCue(scooby)))
                startHeld(i);
            if (_heldIdle && int(i) == scooby && (ready || !waitsForCue(scooby))) {
                const SequenceStep idle = *_heldIdle;
                _heldIdle.reset();
                if (idle.op == kLine)
                    startLine(idle, kScooby, false);
                else
                    (void)p.play(idle.value);
            }
            // Cue 0 ends a part: standing again, and done with unless the
            // character's line still plays (0x4418ac, 0x4418b9). Cue 2 lets
            // the sequence go on while the part plays (0x441820).
            const bool talking =
                (int(i) == _talker && _speaking > 0) ||
                std::any_of(_saidOn.begin(), _saidOn.end(), [&](const auto &on) { return on.first == i; });
            if (std::find(cues.begin(), cues.end(), kEndCue) != cues.end()) {
                if (_playing[i]->character)
                    (void)p.play(kStandingMark);
                if (!talking)
                    done(i);
            }
            if (std::find(cues.begin(), cues.end(), kGoOnCue) != cues.end())
                done(i);
            // The Snack box's cue 0 has it stand at its part 231 again, the
            // count drawn over it, as after the shake of a Snack taken out
            // or a step 10 (0x44252f, 0x4428e0).
            if (_layout.toolbar && _layout.toolbar->snackBox >= 0 &&
                i == _scenePlayers + size_t(_layout.toolbar->snackBox) &&
                std::find(cues.begin(), cues.end(), kEndCue) != cues.end()) {
                _countShown = true;
                (void)p.play(kCountMark);
            }
            // Every part a sequence asks for has cue 0 or 2; one run to its
            // end without them is let go, so that a sequence can't wait for
            // ever, where the game's would.
            if (p.finished()) {
                done(i);
                if (_playing[i]->character)
                    (void)p.play(kStandingMark);
            }
        }
        if (_sliding) {
            _sinceStep += slice;
            while (_sliding && _layout.toolbar->stepEvery > 0 && _sinceStep >= _layout.toolbar->stepEvery) {
                _sinceStep -= _layout.toolbar->stepEvery;
                stepToolbar();
            }
        }
        if (_overlayPlayer) {
            _overlayPlayer->advance(slice);
            if (_overlayPlayer->finished()) {
                _overlayPlayer.reset();
                _overlay.reset();
            }
        }
        const bool spoke = _speaking > 0;
        _speaking -= std::min(_speaking, slice);
        // At the line's end the speaker stands again, even from a part
        // asked of them since, and is done with it (0x441b00).
        if (spoke && _speaking == 0 && _talker >= 0) {
            const auto talker = size_t(_talker);
            _talker = -1;
            (void)_players[talker].play(kStandingMark);
            done(talker);
        }
        for (auto on = _saidOn.begin(); on != _saidOn.end();) {
            on->second -= std::min(on->second, slice);
            if (on->second > 0) {
                ++on;
                continue;
            }
            (void)_players[on->first].play(kStandingMark);
            done(on->first);
            on = _saidOn.erase(on);
        }
        if (_lipsPlayer >= 0) {
            _lineClock += slice;
            _sinceLips += slice;
            // The mouth is in the talking part's layer, so it goes with it.
            if (_speaking == 0) {
                stopLips();
            } else if (_sinceLips >= std::max(_playing[size_t(_lipsPlayer)]->lipsEvery, kSlice)) {
                _sinceLips = 0;
                moveLips();
            }
        }
        _waiting -= std::min(_waiting, slice);
        if (_wrongItemWaits && !sayingIdle())
            sayWrongItem();
        if (_film) {
            _filmTime += slice;
            _filmLeft -= std::min(_filmLeft, slice);
            if (_filmLeft == 0)
                _film.reset();
        }
        ms -= slice;
        _clock += slice;
        _sinceFidget += slice;
        // The idle timer runs only while no sequence does, and starts from
        // nothing again after one (0x43e3b6, 0x42fe50).
        if (running()) {
            _sinceFidget = _idleTicks = 0;
        } else if (_sinceFidget == kFidgetEvery) {
            _sinceFidget = 0;
            idleTick();
        }
        step();
        if (_leavingTo && !running())
            goOut();
    }
}

void ScenePlayer::moveLips() {
    const std::vector<LipShape> &lips = _playing[size_t(_lipsPlayer)]->lips;
    // A value each 40 ms, none past the end (0x4116d0).
    const size_t at = _lineClock / kLipsStep;
    const uint8_t value = at < _lips.size() ? _lips[at] : 0;
    size_t shape = lips.size() - 1;
    for (size_t i = 0; i < lips.size(); ++i)
        if (value < lips[i].below) {
            shape = i;
            break;
        }
    // One shape a tick at most, either way.
    _lipShape = std::clamp(shape, _lipShape == 0 ? 0 : _lipShape - 1, _lipShape + 1);
}

void ScenePlayer::stopLips() {
    if (_lipsPlayer < 0)
        return;
    AnimationPlayer &p = _players[size_t(_lipsPlayer)];
    if (p.mark() == kTalkingMark)
        (void)p.play(kStandingMark);
    _lipsPlayer = -1;
}

void ScenePlayer::idleTick() {
    if (_idleTicks < kFidgetTicks) {
        ++_idleTicks;
        fidget();
        return;
    }
    // The fifth tick: the scene's first idle line the first time, then a
    // line or a sequence by the toss of a coin, each from the scene's and
    // the gang's (0x42ffd3, 0x430042).
    _idleTicks = 0;
    const bool first = _idlesPlayed++ == 0;
    if (first && !_layout.idleLines.empty()) {
        sayIdle(_layout.idleLines.front());
    } else if (_random() % 2 == 0) {
        const size_t own = _layout.idleLines.size();
        const size_t all = own + _layout.gangIdleLines.size();
        if (all > 0) {
            const size_t pick = _random() % all;
            sayIdle(pick < own ? _layout.idleLines[pick] : _layout.gangIdleLines[pick - own]);
        }
    } else {
        const size_t own = _layout.idleSequences.size();
        const size_t all = own + _layout.gangIdleSequences.size();
        if (all > 0) {
            const size_t pick = _random() % all;
            runNumber(pick < own ? _layout.idleSequences[pick] : _layout.gangIdleSequences[pick - own]);
        }
    }
}

bool ScenePlayer::sayingIdle() const {
    // Scrappy isn't in the scene, but his help lines count too (0x43f199).
    return ((_talker >= 0 || _lineSpeaker == kScrappy) && _speaking > 0) || (_heldIdle && _heldIdle->op == kLine);
}

void ScenePlayer::sayWrongItem() {
    if (_layout.wrongItemLines.empty())
        return;
    if (sayingIdle()) {
        _wrongItemWaits = true;
        return;
    }
    _wrongItemWaits = false;
    const IdleLine &line = _layout.wrongItemLines[_nextWrongItem];
    _nextWrongItem = (_nextWrongItem + 1) % _layout.wrongItemLines.size();
    const int who = personPlayer(line.person);
    if (who < 0) {
        note("person " + std::to_string(line.person) + " isn't here to say line " + std::to_string(line.line.index));
        return;
    }
    // Said as an idle line is, but whether or not the speaker is busy.
    const SequenceStep step{kLine, line.line.index, line.line.file, 0};
    if (waitsForCue(who))
        _heldIdle = step;
    else
        startLine(step, line.person, false);
}

void ScenePlayer::sayIdle(const IdleLine &line) {
    const int who = personPlayer(line.person);
    if (who < 0) {
        note("person " + std::to_string(line.person) + " isn't here to say line " + std::to_string(line.line.index));
        return;
    }
    // A busy speaker lets it go by (0x4300a9).
    if (busy(size_t(who)))
        return;
    const SequenceStep step{kLine, line.line.index, line.line.file, 0};
    if (waitsForCue(who))
        _heldIdle = step;
    else
        startLine(step, line.person, false);
}

bool ScenePlayer::arrive(std::optional<uint32_t> from, bool firstVisit) {
    _firstVisit = firstVisit;
    int64_t number = -1;
    if (firstVisit && _layout.firstArrival) {
        // The logic and the entrance's first-time flags are passed over (0x43729b).
        number = *_layout.firstArrival;
    } else {
        SceneEvent entered;
        entered.what = SceneEvent::kEntered;
        entered.place = from.value_or(0xffffffffu);
        number = firstHolding(_layout.logic, entered);
        if (number < 0 && from)
            number = pickByPlace(_layout.entrances, _layout.firstEntrances, *from);
    }
    // The start-up sequences only set things up, and the game runs them at
    // once after starting the one picked (0x4373b9, 0x440120): here they run
    // first, as run() replaces what runs, but after the pick, which they
    // could change.
    SceneEvent startup;
    startup.what = SceneEvent::kStartup;
    for (const LogicStatement &l : _layout.startup)
        if (const int64_t s = evaluate(l, startup); s >= 0)
            runNumber(uint32_t(s));
    if (number < 0)
        return false;
    runNumber(uint32_t(number));
    return true;
}

bool ScenePlayer::tryFright(uint8_t level) {
    // The game draws whether or not the scene has a fright (0x43e701).
    const uint32_t roll = draw(0, 100);
    if (!_layout.fright)
        return false;
    if (!_frightChances) {
        note("no fright chances in the scripts");
        return false;
    }
    if (roll >= (*_frightChances)[std::min<size_t>(level, 2)])
        return false;
    runNumber(*_layout.fright);
    return true;
}

bool ScenePlayer::leave(uint32_t to, bool go) {
    SceneEvent click;
    click.target = SceneEvent::kExit;
    click.place = to;
    if (const int64_t number = firstHolding(_layout.logic, click); number >= 0) {
        runNumber(uint32_t(number));
        return true;
    }
    const int64_t number = pickByPlace(_layout.departures, _layout.firstDepartures, to);
    if (number >= 0)
        runNumber(uint32_t(number));
    if (go) {
        _leavingTo = to;
        if (!running())
            goOut();
    }
    return number >= 0;
}

void ScenePlayer::goOut() {
    note("goes to place " + std::to_string(*_leavingTo));
    _goTo = *_leavingTo;
    _leavingTo.reset();
}

bool ScenePlayer::happen(const SceneEvent &event) {
    const int64_t number = firstHolding(_layout.logic, event);
    if (number < 0) {
        if (event.what == SceneEvent::kItemUsed)
            sayWrongItem();
        return false;
    }
    runNumber(uint32_t(number));
    return true;
}

SceneEvent ScenePlayer::hit(int x, int y, const PictureOf &pictureOf) const {
    // What's drawn and the exits, back to front; an exit is behind what's
    // drawn at its own depth, as the scene makes its exits first (0x435701).
    struct Under {
        uint16_t depth;
        const SceneExit *exit;
        const ScenePiece *piece;
    };
    std::vector<ScenePiece> drawn = scenePieces();
    for (ScenePiece &p : overlayPieces())
        drawn.push_back(std::move(p));
    std::vector<Under> under;
    for (const SceneExit &e : _layout.exits)
        under.push_back({e.depth, &e, nullptr});
    for (const ScenePiece &p : drawn)
        under.push_back({p.depth, nullptr, &p});
    std::stable_sort(under.begin(), under.end(), [](const Under &a, const Under &b) { return a.depth < b.depth; });
    SceneEvent event;
    // The game's pictures take a click where their transparency is at most
    // 254 (0x43c87a): anywhere not wholly clear.
    for (auto u = under.rbegin(); u != under.rend(); ++u) {
        if (u->exit) {
            const SceneExit &e = *u->exit;
            if (x < e.left || x >= e.right || y < e.top || y >= e.bottom)
                continue;
            event.target = SceneEvent::kExit;
            event.place = e.place;
            event.cursor = e.cursor;
            event.helps = e.help.has_value();
            return event;
        }
        const ScenePiece &p = *u->piece;
        const image::Image *picture = pictureOf ? pictureOf(p.picture) : nullptr;
        if (!picture || x < p.x || y < p.y || x >= p.x + picture->w || y >= p.y + picture->h ||
            picture->pixel(x - p.x, y - p.y)[3] == 0)
            continue;
        if (p.actor < 0)
            return event;
        const SceneActor &a = _layout.actors[size_t(p.actor)];
        event.cursor = a.cursor;
        // The characters show it whether or not they have a line (0x42f2fb).
        event.helps = a.character || a.help;
        event.actor = p.actor;
        if (a.character) {
            event.target = SceneEvent::kPerson;
            event.person = a.person;
        } else if (a.clickable || a.numbered) {
            event.target = SceneEvent::kObject;
            event.object = a.number;
        }
        return event;
    }
    return event;
}

bool ScenePlayer::clickAt(int x, int y, const PictureOf &pictureOf, std::optional<uint32_t> item) {
    // The state waiting for the main menu's sound takes no clicks.
    if (running() || _toMenuIn)
        return false;
    SceneEvent event = hit(x, y, pictureOf);
    if (_helping) {
        helpOn(event);
        return false;
    }
    if (_snackHeld) {
        if (event.target == SceneEvent::kObject)
            return false;
        _snackHeld = false;
        if (event.target == SceneEvent::kPerson && (event.person == kScooby || event.person == kShaggy)) {
            note("gives a Scooby Snack to person " + std::to_string(event.person));
            giveSnack(uint16_t(event.person));
            // The Snack state ends filling the toolbar again, either way (0x43fbc5, 0x43f956).
            refillToolbar();
            return running();
        }
        note("gives a Scooby Snack to nothing that takes one");
        sayWrongItem();
        refillToolbar();
        return false;
    }
    static const char *const kOn[] = {"the exit to place ", "object ", "person ", "nothing"};
    const uint32_t number = event.target == SceneEvent::kExit     ? event.place
                            : event.target == SceneEvent::kObject ? event.object
                                                                  : event.person;
    std::string on = kOn[std::min<uint32_t>(event.target, SceneEvent::kNothing)];
    if (event.target != SceneEvent::kNothing)
        on += std::to_string(number);
    if (item) {
        event.what = SceneEvent::kItemUsed;
        event.item = *item;
        note("uses item " + std::to_string(*item) + " on " + on);
        // Used on nothing, the game says it without trying the rules (0x43e300, 0x43e310), as far as is known.
        if (event.target == SceneEvent::kNothing) {
            sayWrongItem();
            return false;
        }
        return happen(event);
    }
    note("clicks " + on);
    if (event.target == SceneEvent::kExit)
        return leave(event.place);
    // What can be clicked is never tried against the rules (0x43e6b0).
    if (event.actor >= 0 && _layout.actors[size_t(event.actor)].clickable) {
        if (tryFright(uint8_t(std::clamp(variable(3), 0, 2))))
            return true;
        playClickable(size_t(event.actor));
        return false;
    }
    if (event.target == SceneEvent::kNothing)
        return false;
    if (happen(event))
        return true;
    if (event.target == SceneEvent::kObject)
        return playObjectSequence(event.object);
    if (event.target == SceneEvent::kPerson && event.actor >= 0)
        clickPerson(size_t(event.actor));
    return false;
}

bool ScenePlayer::playObjectSequence(uint32_t object) {
    // The game looks it up twice, once to see that there is one and once to
    // play it, each drawing a number, so the scene's draws move on by two
    // (0x43ed7b, 0x43eda6, 0x437c40).
    std::vector<uint32_t> numbers;
    for (const ObjectSequence &o : _layout.objectSequences)
        if (o.object == object)
            numbers.push_back(o.number);
    if (numbers.empty())
        return false;
    (void)draw(0, uint32_t(numbers.size() - 1));
    runNumber(numbers[draw(0, uint32_t(numbers.size() - 1))]);
    return true;
}

void ScenePlayer::playClickable(size_t actor) {
    const int player = playerOf(actor);
    if (player < 0 || busy(size_t(player)))
        return;
    const SceneActor &a = _layout.actors[actor];
    uint16_t &next = _nextClick[actor];
    const uint16_t part = uint16_t(kClickableStillMark + 1 + next);
    next = uint16_t(next + 1 >= a.clickParts ? 0 : next + 1);
    if (_players[size_t(player)].play(part))
        note(a.from + " has no part " + std::to_string(part));
}

void ScenePlayer::clickPerson(size_t actor) {
    const int player = playerOf(actor);
    if (player < 0 || busy(size_t(player)))
        return;
    const SceneActor &a = _layout.actors[actor];
    bool fidgets = false;
    for (uint16_t mark = kFirstIdleMark; mark <= kLastIdleMark; ++mark)
        fidgets = fidgets || hasPart(size_t(player), mark);
    const bool says = !a.clickLines.empty();
    // With both, a fidget while a line is said, else an even toss says a line.
    bool line = says;
    if (says && fidgets)
        line = !sayingIdle() && (_random() & 1) == 0;
    if (!line) {
        if (fidgets)
            fidgetOne(size_t(player));
        return;
    }
    if (sayingIdle())
        return;
    uint16_t &next = _nextClick[actor];
    if (next >= a.clickLines.size())
        next = 0;
    const auto &[part, said] = a.clickLines[next++];
    startLine({kLine, said.index, said.file, 0}, a.person, false, part);
}

uint32_t ScenePlayer::cursorAt(int x, int y, const PictureOf &pictureOf, std::optional<uint32_t> item) const {
    if (running() || _toMenuIn)
        return kNoCursor;
    // The toolbar's buttons have no help, and show the paw (seen in the game).
    const bool onToolbar = toolbarAt(x, y, pictureOf).part != ToolbarHit::kNone;
    if (_helping)
        return !onToolbar && hit(x, y, pictureOf).helps ? kHelpCursor : kNoHelpCursor;
    if (_snackHeld)
        return kSnackCursor;
    if (item)
        return kFirstItemCursor + *item;
    return onToolbar ? kPawCursor : hit(x, y, pictureOf).cursor;
}

bool ScenePlayer::takeSnack() {
    if (variable(0) > 0) {
        // The Snack state hides the count as it starts (0x43fa39).
        _snackHeld = true;
        hideCount();
        return true;
    }
    if (_noSnackLines.empty() || sayingIdle())
        return false;
    if (_nextNoSnack >= _noSnackLines.size())
        _nextNoSnack = 0;
    const ResourceRef line = _noSnackLines[_nextNoSnack++];
    startLine({kLine, line.index, line.file, 0}, kScrappy, false);
    return false;
}

void ScenePlayer::giveSnack(uint16_t person) {
    const int who = personPlayer(person);
    if (who < 0 || busy(size_t(who))) {
        note("person " + std::to_string(person) + " is busy, and keeps from the Snack");
        return;
    }
    if (hasPart(size_t(who), kSnackMark)) {
        if (waitsForCue(who))
            _heldIdle = SequenceStep{kPart, kSnackMark, 0, 0};
        else if (_players[size_t(who)].play(kSnackMark))
            (void)_players[size_t(who)].play(kStandingMark);
    }
    // Taking it sends the toolbar down, or up if it is down (0x438260, 0x4382d2); at the
    // pyramid's entrance and the Sphinx's rear, only once the last one needed is given
    // (0x4558c0, 0x45d260).
    bool slide = true;
    if (_snacksNeeded >= 0) {
        const auto needed = uint32_t(_snacksNeeded);
        if (variable(needed) > 0)
            setVariable(needed, variable(needed) - 1);
        slide = variable(needed) == 0;
    }
    setVariable(0, variable(0) - 1);
    if (slide)
        slideToolbar();
    if (_camp)
        setFlag(5, true);
    SceneEvent given;
    given.what = SceneEvent::kSnackGiven;
    (void)happen(given);
}

void ScenePlayer::helpOn(const SceneEvent &event) {
    std::optional<ResourceRef> help;
    if (event.target == SceneEvent::kExit) {
        // Here, unlike for the others, a line being said keeps help mode on (0x43f14b).
        if (sayingIdle()) {
            note("help waits for the line being said");
            return;
        }
        for (const SceneExit &e : _layout.exits)
            if (e.place == event.place) {
                help = e.help;
                break;
            }
    } else if (event.target == SceneEvent::kPerson) {
        // The first of the scene's characters with the number (0x437a20).
        for (const SceneActor &a : _layout.actors)
            if (a.character && a.person == event.person) {
                help = a.help;
                break;
            }
    } else if (event.target == SceneEvent::kObject) {
        // Only the picture objects are looked up by number (0x437cd0, 0x43621d).
        for (const SceneActor &a : _layout.actors)
            if (a.numbered && a.animation < 0 && a.number == event.object) {
                help = a.help;
                break;
            }
    }
    _helping = false;
    if (!help || sayingIdle()) {
        note("help ends with nothing said");
        return;
    }
    startLine({kLine, help->index, help->file, 0}, kScrappy, false);
}

int64_t ScenePlayer::firstHolding(const std::vector<LogicStatement> &statements, const SceneEvent &event) const {
    for (const LogicStatement &l : statements)
        if (const int64_t number = evaluate(l, event); number >= 0)
            return number;
    return -1;
}

int64_t ScenePlayer::evaluate(const LogicStatement &statement, const SceneEvent &event) const {
    enum {
        kWhat = 0,
        kItem = 1,
        kPerson = 2,
        kObject = 3,
        kExitTo = 4,
        kCameFrom = 5,
        kHas = 6,
        kHasNot = 7,
        kCompare = 8,
        kPlay = 14,
    };
    int64_t number = -1;
    const std::vector<LogicTerm> &t = statement.terms;
    for (size_t i = 0; i < t.size(); ++i) {
        const uint32_t v = t[i].value;
        bool holds = true;
        switch (t[i].kind) {
        case kPlay:
            number = v;
            break;
        case kWhat:
            holds = v == event.what;
            break;
        case kItem:
            holds = event.what == SceneEvent::kItemUsed && v == event.item;
            break;
        case kPerson:
            holds = event.target == SceneEvent::kPerson && v == event.person;
            break;
        case kObject:
            holds = event.target == SceneEvent::kObject && v == event.object;
            break;
        case kExitTo:
            holds = event.target == SceneEvent::kExit && v == event.place;
            break;
        case kCameFrom:
            holds = v == event.place;
            break;
        case kHas:
        case kHasNot:
            holds = hasItem(v) == (t[i].kind == kHas);
            break;
        case kCompare: {
            // The next two terms are what is compared, signed (0x437780, 0x437a08).
            if (i + 2 >= t.size())
                return -1;
            const int32_t a = operand(t[i + 1]);
            const int32_t b = operand(t[i + 2]);
            i += 2;
            switch (v) {
            case 0:
                holds = a == b;
                break;
            case 1:
                holds = a != b;
                break;
            case 2:
                holds = a < b;
                break;
            case 3:
                holds = a <= b;
                break;
            case 4:
                holds = a > b;
                break;
            case 5:
                holds = a >= b;
                break;
            default:
                holds = false;
                break;
            }
            break;
        }
        default:
            // An operand on its own is passed over.
            break;
        }
        if (!holds)
            return -1;
    }
    return number;
}

int32_t ScenePlayer::operand(const LogicTerm &term) const {
    enum { kVariable = 9, kFlag = 10, kNumber = 11, kTruth = 12, kNotSeen = 13 };
    switch (term.kind) {
    case kVariable:
        return variable(term.value);
    case kFlag:
        return flag(term.value) ? 1 : 0;
    case kNumber:
        return int32_t(term.value);
    case kTruth:
        // Whether its number isn't 0 (0x419ce0).
        return term.value != 0 ? 1 : 0;
    case kNotSeen:
        // Whether the scene hasn't been seen before (0x4378a1, 0x430f50).
        return _firstVisit ? 1 : 0;
    default:
        // Any other leaves what it is compared with unset; the game's stays 0.
        return 0;
    }
}

void ScenePlayer::setItem(uint32_t item, bool has) {
    const auto at = std::find(_items.begin(), _items.end(), item);
    if (has && at == _items.end())
        _items.push_back(item);
    else if (!has && at != _items.end())
        _items.erase(at);
}

int32_t ScenePlayer::variable(uint32_t variable) const {
    const auto at = _variables.find(variable);
    return at == _variables.end() ? 0 : at->second;
}

void ScenePlayer::setVariable(uint32_t variable, int32_t value) {
    _variables[variable] = value;
}

void ScenePlayer::setFlag(uint32_t flag, bool on) {
    if (flag >= _flags.size())
        _flags.resize(size_t(flag) + 1, false);
    _flags[flag] = on;
}

int64_t ScenePlayer::pickByPlace(const std::vector<PlaceSequence> &sequences, const std::vector<PlaceFlag> &firsts,
                                 uint32_t place) {
    enum { kFirst, kLater, kAny } when = kAny;
    // The flag is set even if no sequence goes with the place.
    for (const PlaceFlag &f : firsts) {
        if (f.place != place)
            continue;
        if (flag(f.flag)) {
            when = kLater;
        } else {
            when = kFirst;
            setFlag(f.flag, true);
            note("flag " + std::to_string(f.flag) + " = 1");
        }
    }
    std::vector<uint32_t> numbers;
    for (const PlaceSequence &s : sequences)
        if (s.place == place)
            numbers.push_back(s.number);
    if (numbers.empty())
        return -1;
    const auto last = uint32_t(numbers.size() - 1);
    if (when == kFirst)
        return numbers[0];
    if (when == kLater)
        return last == 0 ? -1 : numbers[draw(1, last)];
    return numbers[draw(0, last)];
}

uint32_t ScenePlayer::draw(uint32_t low, uint32_t high) {
    return low + _random() % (high - low + 1);
}

void ScenePlayer::runNumber(uint32_t number) {
    for (const NumberedSequence &s : _layout.sequences)
        if (s.number == number && s.entry >= 0) {
            if (Error e = run(size_t(s.entry), _sceneLineInfo, _sceneFilmLength))
                note(e.message);
            return;
        }
    note("no sequence " + std::to_string(number));
}

bool ScenePlayer::hasPart(size_t player, uint16_t mark) const {
    const std::vector<AnimationFrame> &frames = _animations[player].frames;
    return std::any_of(frames.begin(), frames.end(), [mark](const AnimationFrame &f) { return f.mark == mark; });
}

bool ScenePlayer::busy(size_t player) const {
    // Scooby is while a line or part waits in his queue for his cue (0x42fb30, set at 0x42f682 and
    // 0x42f6f2, cleared at 0x42f8ff); the others while their animation's thread runs, not stopped on a
    // frame that waits or at its end (0x42ef60, 0x406550, 0x407100).
    if (_playing[player]->person == kScooby)
        return _heldIdle || _held;
    const AnimationPlayer &p = _players[player];
    return !p.finished() && !p.held();
}

void ScenePlayer::fidget() {
    // The scene's characters only: Scrappy on the toolbar has no idle parts.
    std::vector<size_t> characters;
    for (size_t i = 0; i < _scenePlayers; ++i)
        if (_playing[i]->character)
            characters.push_back(i);
    if (characters.empty())
        return;
    // Any of them, at random; one without idle parts lets the tick go by (0x42ff50, 0x42ef70).
    const size_t who = characters[_random() % characters.size()];
    bool idles = false;
    for (uint16_t mark = kFirstIdleMark; mark <= kLastIdleMark; ++mark)
        idles = idles || hasPart(who, mark);
    if (!idles || busy(who))
        return;
    fidgetOne(who);
}

void ScenePlayer::fidgetOne(size_t who) {
    // Each plays their own idle parts in turn, 3, 4, 5, as far as they have them (0x42f190).
    const uint16_t part = _nextIdle[who];
    _nextIdle[who] = part < kLastIdleMark && hasPart(who, uint16_t(part + 1)) ? uint16_t(part + 1) : kFirstIdleMark;
    if (waitsForCue(int(who)))
        _heldIdle = SequenceStep{kPart, part, 0, 0};
    else if (_players[who].play(part))
        (void)_players[who].play(kStandingMark);
}

std::vector<ScenePiece> ScenePlayer::pieces(const PictureOf &pictureOf) const {
    std::vector<ScenePiece> out = scenePieces();
    for (std::vector<ScenePiece> more : {toolbarPieces(pictureOf), overlayPieces()})
        out.insert(out.end(), more.begin(), more.end());
    return out;
}

std::vector<ScenePiece> ScenePlayer::scenePieces() const {
    std::vector<ScenePiece> out;
    auto next = _players.begin();
    for (size_t i = 0; i < _layout.actors.size(); ++i) {
        const SceneActor &a = _layout.actors[i];
        if (a.animation < 0) {
            if (!_hidden[i])
                out.push_back({a.picture, a.x, a.y, a.depth, a.from, int(i)});
            continue;
        }
        // The speaker's mouth is shown in its layer, where their part puts it (0x441cdb).
        const bool speaking = _lipsPlayer >= 0 && _playing[size_t(_lipsPlayer)] == &a;
        const AnimationPlayer &player = *next++;
        if (_hidden[i])
            continue;
        for (const ShownLayer &l : player.shown()) {
            const bool mouth = speaking && l.layer == a.lipsLayer;
            out.push_back(
                {mouth ? a.lips[_lipShape].picture : l.picture, l.x + a.x, l.y + a.y, a.depth, a.from, int(i)});
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const ScenePiece &a, const ScenePiece &b) { return a.depth < b.depth; });
    return out;
}

std::vector<ScenePiece> ScenePlayer::overlayPieces() const {
    std::vector<ScenePiece> out;
    if (_overlayPlayer)
        for (const ShownLayer &l : _overlayPlayer->shown())
            out.push_back({l.picture, l.x, l.y, kOverlayDepth, _overlay->name});
    return out;
}

std::vector<ScenePiece> ScenePlayer::toolbarPieces(const PictureOf &pictureOf, std::vector<ToolbarHit> *parts) const {
    if (!_layout.toolbar)
        return {};
    const Toolbar &t = *_layout.toolbar;
    std::vector<ScenePiece> out;
    std::vector<ToolbarHit> of;
    const auto add = [&](ScenePiece piece, ToolbarHit hit) {
        piece.x += _toolbarX;
        out.push_back(std::move(piece));
        of.push_back(hit);
    };
    if (t.mainMenu)
        add(*t.mainMenu, {ToolbarHit::kMainMenu, 0, std::nullopt});
    if (t.suspectsAndClues)
        add(*t.suspectsAndClues, {ToolbarHit::kSuspectsAndClues, 0, std::nullopt});
    // A slot holds the item given first of those still held, the next the next (0x401d20); an empty
    // slot shows the one picture, a full one the other under the item's (0x443e50).
    for (size_t i = 0; i < t.slots.size(); ++i) {
        const auto item = i < _slotItems.size() ? t.items.find(_slotItems[i]) : t.items.end();
        const bool full = item != t.items.end();
        ToolbarHit slot{ToolbarHit::kSlot, i, std::nullopt};
        if (full)
            slot.item = item->first;
        add({full ? t.fullSlot : t.emptySlot, t.slots[i].x, t.slots[i].y, t.slotDepth, "slot"}, slot);
        if (full)
            add({item->second, t.slots[i].x, t.slots[i].y, t.itemDepth, "item " + std::to_string(item->first)}, slot);
    }
    auto next = _players.begin() + std::ptrdiff_t(_scenePlayers);
    for (size_t i = 0; i < t.animations.size(); ++i) {
        const SceneActor &a = t.animations[i];
        const AnimationPlayer &player = *next++;
        const ToolbarHit hit{int(i) == t.snackBox ? ToolbarHit::kSnackBox
                             : a.character        ? ToolbarHit::kScrappy
                                                  : ToolbarHit::kMysteryMachine,
                             0, std::nullopt};
        const bool speaking = _lipsPlayer >= 0 && _playing[size_t(_lipsPlayer)] == &a;
        for (const ShownLayer &l : player.shown()) {
            const bool mouth = speaking && l.layer == a.lipsLayer;
            add({mouth ? a.lips[_lipShape].picture : l.picture, l.x + a.x, l.y + a.y, a.depth, a.from}, hit);
        }
        // The Snack box shows the count, two digits, the tens even if 0, side by side and centred on the
        // count's point from the box's (0x442940).
        if (int(i) == t.snackBox && t.digits.size() == 10 && _countShown) {
            const auto snacks = uint32_t(std::max(0, _count));
            const ResourceRef tens = t.digits[snacks / 10 % 10];
            const ResourceRef ones = t.digits[snacks % 10];
            const auto width = [&pictureOf](const ResourceRef &digit) {
                const image::Image *picture = pictureOf ? pictureOf(digit) : nullptr;
                return picture ? picture->w : 0;
            };
            const int x = a.x + t.count.x - (width(tens) + width(ones)) / 2;
            add({tens, x, a.y + t.count.y, a.depth, "count"}, hit);
            add({ones, x + width(tens), a.y + t.count.y, a.depth, "count"}, hit);
        }
    }
    // Once the gang have found it, the diary (0x401e93, 0x444380).
    if (t.diary && _diaryShown)
        add(*t.diary, {ToolbarHit::kDiary, 0, std::nullopt});
    std::vector<size_t> order(out.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&out](size_t a, size_t b) { return out[a].depth < out[b].depth; });
    std::vector<ScenePiece> sorted;
    for (size_t i : order) {
        sorted.push_back(out[i]);
        if (parts)
            parts->push_back(of[i]);
    }
    return sorted;
}

void ScenePlayer::refillToolbar() {
    _slotItems.assign(_items.begin(), _items.begin() + std::ptrdiff_t(std::min<size_t>(_items.size(), 4)));
    _count = variable(0);
    _countShown = true;
    _diaryShown = flag(4);
    if (_layout.toolbar)
        playOnToolbar(_layout.toolbar->snackBox, kCountMark);
}

void ScenePlayer::hideCount() {
    _countShown = false;
    if (_layout.toolbar)
        playOnToolbar(_layout.toolbar->snackBox, kSnackOutMark);
}

void ScenePlayer::dropSnack() {
    if (!_snackHeld)
        return;
    _snackHeld = false;
    refillToolbar();
}

void ScenePlayer::giveItem(uint32_t item) {
    if (hasItem(item))
        return;
    if (item == kWholeScarab && hasItem(kHalfScarab)) {
        setItem(kHalfScarab, false);
        refillToolbar();
    } else if ((item == kCharcoal && hasItem(kPapyrus)) || (item == kPapyrus && hasItem(kCharcoal))) {
        setItem(item == kCharcoal ? kPapyrus : kCharcoal, false);
        refillToolbar();
        item = kCharcoalPapyrus;
    }
    setItem(item, true);
    onceUp(OnceUp::kRefill);
}

void ScenePlayer::setToolbarUp(bool up) {
    if (!_layout.toolbar)
        return;
    _sliding = false;
    _toolbarX = up ? 0 : _layout.toolbar->downX;
    playOnToolbar(_layout.toolbar->van, kVanStandingMark);
}

void ScenePlayer::slideToolbar() {
    if (!_layout.toolbar || _sliding)
        return;
    playOnToolbar(_layout.toolbar->van, kVanStartingMark);
    _sliding = true;
    _slidingDown = toolbarUp();
    _braking = false;
    _sinceStep = 0;
    // The slide's thread is taken to step first as it starts (0x423d70).
    stepToolbar();
}

void ScenePlayer::onceUp(OnceUp then) {
    if (!_layout.toolbar || toolbarUp()) {
        if (then == OnceUp::kRefill)
            refillToolbar();
        else if (then == OnceUp::kHideCount)
            hideCount();
        return;
    }
    if (_sliding)
        return;
    _onceUp = then;
    slideToolbar();
}

void ScenePlayer::stepToolbar() {
    const Toolbar &t = *_layout.toolbar;
    const int x = _toolbarX + t.step;
    const auto stop = [&](int at) {
        _toolbarX = at;
        _sliding = false;
        playOnToolbar(t.van, kVanStandingMark);
    };
    if (_slidingDown) {
        // Down: off the screen's right edge, the van braking as it goes, then on from the left until only
        // the van shows (0x444c34).
        if (_toolbarX < t.downX) {
            if (x >= t.downX)
                stop(t.downX);
            else
                _toolbarX = x;
        } else if (x >= kScreenW) {
            if (!_braking)
                playOnToolbar(t.van, kVanBrakingMark);
            _braking = true;
            _toolbarX = -kScreenW;
        } else {
            _toolbarX = x;
        }
        return;
    }
    // Up: across until it is all on the screen, the van braking for the last of the way (0x444da5).
    if (x >= 0) {
        stop(0);
        const OnceUp then = std::exchange(_onceUp, OnceUp::kNothing);
        if (then == OnceUp::kRefill)
            refillToolbar();
        else if (then == OnceUp::kHideCount)
            hideCount();
        return;
    }
    if (x >= -t.downX - kScreenW && !_braking) {
        playOnToolbar(t.van, kVanBrakingMark);
        _braking = true;
    }
    _toolbarX = x;
}

void ScenePlayer::playOnToolbar(int index, uint16_t mark) {
    if (index < 0)
        return;
    AnimationPlayer &p = _players[_scenePlayers + size_t(index)];
    if (p.play(mark))
        note(_layout.toolbar->animations[size_t(index)].from + " has no part " + std::to_string(mark));
}

ToolbarHit ScenePlayer::toolbarAt(int x, int y, const PictureOf &pictureOf) const {
    std::vector<ToolbarHit> parts;
    const std::vector<ScenePiece> drawn = toolbarPieces(pictureOf, &parts);
    for (size_t i = drawn.size(); i-- > 0;) {
        const ScenePiece &p = drawn[i];
        const image::Image *picture = pictureOf ? pictureOf(p.picture) : nullptr;
        if (picture && x >= p.x && y >= p.y && x < p.x + picture->w && y < p.y + picture->h &&
            picture->pixel(x - p.x, y - p.y)[3] != 0)
            return parts[i];
    }
    return {};
}

std::optional<uint32_t> ScenePlayer::clickToolbar(const ToolbarHit &hit, std::optional<uint32_t> item) {
    if (running() || _toMenuIn || hit.part == ToolbarHit::kNone)
        return item;
    if (_helping || _snackHeld || item) {
        _helping = false;
        dropSnack();
        return std::nullopt;
    }
    switch (hit.part) {
    case ToolbarHit::kScrappy:
        _helping = true;
        break;
    case ToolbarHit::kSnackBox:
        (void)takeSnack();
        break;
    case ToolbarHit::kSlot:
        return hit.item;
    // The main menu's button plays theCommonApplicationData's sound, then
    // goes to the menu, place 8 (0x43e9e6, 0x435140).
    // It waits in WaitForSoundToFinishState, the cursor hidden (0x43fc50),
    // until the sound's channel says it has ended (0x41c4f0, 0x43fea0).
    case ToolbarHit::kMainMenu: {
        const LineInfo &info = _lineInfo ? _lineInfo : _sceneLineInfo;
        const uint32_t ms = _mainMenuSound && info ? info(*_mainMenuSound).milliseconds : 0;
        if (_mainMenuSound) {
            _lines.push_back({*_mainMenuSound, kNoSpeaker, _clock});
            note("plays sound " + std::to_string(_mainMenuSound->index) + " in file " +
                 std::to_string(_mainMenuSound->file));
        }
        _toMenuIn = ms;
        if (ms == 0)
            goToMenu();
        break;
    }
    // The poster and the diary are buttons 3 and 8, which go to the
    // board's place and the diary's, as an exit does (0x404020, 0x43ca30).
    case ToolbarHit::kSuspectsAndClues:
        note("goes to place " + std::to_string(kSuspectsAndCluesPlace));
        _goTo = kSuspectsAndCluesPlace;
        break;
    case ToolbarHit::kMysteryMachine:
        slideToolbar();
        break;
    case ToolbarHit::kDiary:
        note("goes to place " + std::to_string(kDiaryPlace));
        _goTo = kDiaryPlace;
        break;
    case ToolbarHit::kNone:
        break;
    }
    return std::nullopt;
}

} // namespace reluva::scoobydoo
