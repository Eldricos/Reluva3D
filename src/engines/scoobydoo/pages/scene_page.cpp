// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Scenes page: a scene played from the scripts, as mms-scene-play
// plays it, with a sequence run in it when asked, its lines and films
// heard and its films shown (docs/engines/scoobydoo/games/jinx/systems/scripts.md).
//   Left/Right: previous/next scene   Up/Down: previous/next sequence
//   PageUp/PageDown: ten sequences at a time   Enter: run the sequence
//   Space: pause or go on   R: the scene from its start
//   A: the scene's first arrival   E: its entrance from each place in turn
//   X: its exit to each place in turn   F: its fright
//   A click: on what's there, as the game takes it, with the item held
//   I: the next item the scene's rules name to hold, or none
//   H: help mode, as Scrappy's button starts it, or out of it
//   S: a Scooby Snack held, as the Snack box gives one, or put back
//   Backspace: the game's Escape, which the viewer keeps for itself: it
//   ends help mode, and closes the diary and the map
// The pointer is the game's cursor for what it is over, or for the item
// held, and hidden while a sequence runs. The toolbar's poster opens the
// Suspects and Clues board, its diary the diary, and the dig site's map
// the large map, each played as the game plays it, over the scene at
// half its brightness for the diary and the map; leaving one comes back
// into the scene from it. The menus' saves are the players' in the game's
// save folder, the hosted game's own (game/progress.h); without one,
// they are only noted.

#include "engines/scoobydoo/game/places.h"
#include "common/maths.h"
#include "engines/scoobydoo/game/progress.h"
#include "engines/scoobydoo/game/screens.h"
#include "engines/scoobydoo/pages/pages.h"

#include "common/events.h"
#include "common/stream.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <optional>
#include <set>

namespace reluva::scoobydoo {

namespace {

constexpr uint64_t kDrawEvery = 40; // milliseconds
constexpr uint64_t kLongestStep = 200;
// The places the screens are, which the page opens in place of the scene (0x403d30).
constexpr uint32_t kBoardPlace = 10;
constexpr uint32_t kDiaryPlace = 11;
constexpr uint32_t kMapPlace = 38;
// SCENE_EXIT_GAME, where the program ends, as Yes on the Quit screen goes (0x455de0).
constexpr uint32_t kExitPlace = 50;
// The Sound screen's three volumes, 0 to 1,024 (0x4334a0).
constexpr uint32_t kMusicVolume = 4;
constexpr uint32_t kDialogVolume = 5;
constexpr uint32_t kEffectsVolume = 6;
constexpr double kVolumeTop = 1024;
// The menus.
constexpr uint32_t kLevelPlace = 3;
constexpr uint32_t kQuitPlace = 4;
constexpr uint32_t kSignInPlace = 5;
constexpr uint32_t kMainMenuPlace = 8;
constexpr uint32_t kSoundPlace = 9;
// The puzzles, by their MummyApplication offsets.
constexpr uint32_t kFruitStallPlace = 19;
constexpr uint32_t kRugGamePlace = 23;
constexpr uint32_t kBottleGamePlace = 25;
constexpr uint32_t kPrizeMachinePlace = 26;
constexpr uint32_t kPulleyPuzzlePlace = 29;
constexpr uint32_t kDoorPuzzlePlace = 32;
constexpr uint32_t kMiniComputerPlace = 37;

bool isMenu(uint32_t place) {
    return place == kLevelPlace || place == kQuitPlace || place == kSignInPlace || place == kMainMenuPlace ||
           place == kSoundPlace;
}

// How many characters two names start with alike.
size_t alike(const std::string &a, const std::string &b) {
    size_t n = 0;
    while (n < a.size() && n < b.size() && a[n] == b[n])
        ++n;
    return n;
}

bool endsWith(const std::string &s, const std::string &end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

class ScenePage : public Page {
public:
    ScenePage(Surface &screen, GameData &data, audio::Mixer *mixer, std::filesystem::path saves)
        : _screen(screen), _data(data), _mixer(mixer), _saves(std::move(saves)) {
        const ScriptFile &file = _data.scripts();
        for (size_t i = 0; i < file.entries().size(); ++i) {
            const std::string &cls = file.classOf(i).name;
            SceneLayout layout;
            // A place's CommonInteractionScene has the gang as its scene
            // has them, and nothing of its own to see.
            if (endsWith(cls, "Scene") && cls != "CommonInteractionScene" && !readSceneLayout(file, i, layout))
                _scenes.push_back(i);
            else if (cls == "Sequence")
                _sequences.push_back(i);
        }
        // Without them, the pointer is the system's.
        (void)readCursors(file, _cursors);
        // A new game's state, for no one, until a player signs in.
        (void)loadGame(file, newSavedGame({}), _player, _placesSeen);
    }

    ~ScenePage() override {
        stopSounds();
        playMusic(std::nullopt);
    }
    ScenePage(const ScenePage &) = delete;
    ScenePage &operator=(const ScenePage &) = delete;

    const char *name() const override { return "Scenes"; }
    size_t count() const override { return _scenes.size(); }

    void activate(uint64_t nowMs) override {
        if (!_opened)
            openScene(nowMs);
        _last = nowMs;
        setPaused(_paused);
        draw(nowMs);
    }

    void deactivate() override { setPaused(true); }

    void handleClick(int x, int y, uint64_t nowMs) override {
        if (!_error.empty() || y >= kPictureH)
            return;
        _paused = false;
        _last = nowMs;
        const auto pictureOf = [this](const ResourceRef &p) { return _data.picture(p); };
        if (_shown) {
            _shown->pressAt(x, y, pictureOf);
            takeFromScreen();
            draw(nowMs);
            return;
        }
        if (const ToolbarHit hit = _player.toolbarAt(x, y, pictureOf); hit.part != ToolbarHit::kNone) {
            _held = _player.clickToolbar(hit, _held);
            _note = _player.helping()     ? std::string("help: click what Scrappy is to say")
                    : _player.snackHeld() ? "holds a Scooby Snack, of " + std::to_string(_player.variable(0))
                    : _held               ? "holds item " + std::to_string(*_held)
                                          : std::string();
            takeWhatStarted();
            draw(nowMs);
            return;
        }
        const bool played = _player.clickAt(x, y, pictureOf, _held ? std::optional<uint32_t>(*_held) : std::nullopt);
        if (played)
            stopSounds();
        takeWhatStarted();
        draw(nowMs);
    }

    // A screen's buttons are clicked as they are let go; the scene takes a click as it is pressed.
    void handleRelease(int x, int y, uint64_t nowMs) override {
        if (!_error.empty() || !_shown)
            return;
        _last = nowMs;
        _shown->releaseAt(x, y, [this](const ResourceRef &p) { return _data.picture(p); });
        takeFromScreen();
        draw(nowMs);
    }

    void handleMove(int x, int y) override {
        _mouseX = x;
        _mouseY = y;
        if (_shown) {
            _shown->moveTo(x, y, [this](const ResourceRef &p) { return _data.picture(p); });
            takeFromScreen();
        }
    }

    const Cursor *cursor(uint64_t nowMs) override {
        if (!_error.empty() || _mouseX < 0 || _mouseY < 0 || _mouseX >= kPageW || _mouseY >= kPictureH)
            return nullptr;
        const auto pictureOf = [this](const ResourceRef &p) { return _data.picture(p); };
        const uint32_t number = _shown ? _shown->cursorAt(_mouseX, _mouseY, pictureOf)
                                       : _player.cursorAt(_mouseX, _mouseY, pictureOf,
                                                          _held ? std::optional<uint32_t>(*_held) : std::nullopt);
        // The game's own pointer hidden, not the system's shown.
        static const Cursor kHidden{1, 1, 0, 0, std::vector<uint8_t>(4, 0)};
        if (number == kNoCursor)
            return &kHidden;
        const auto found = std::find_if(_cursors.begin(), _cursors.end(),
                                        [number](const GameCursor &c) { return c.number == number; });
        if (found == _cursors.end() || found->pictures.empty())
            return nullptr;
        if (number != _cursorShown)
            cursorChanged(*found);
        const size_t frame = found->every ? size_t(nowMs / found->every % found->pictures.size()) : 0;
        const auto key = std::make_pair(number, frame);
        auto made = _cursorPictures.find(key);
        if (made == _cursorPictures.end()) {
            Cursor c;
            if (const image::Image *picture = _data.picture(found->pictures[frame]))
                c = {picture->w, picture->h, found->hotX, found->hotY, picture->rgba};
            made = _cursorPictures.emplace(key, std::move(c)).first;
        }
        return made->second.empty() ? nullptr : &made->second;
    }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int scenes = int(_scenes.size());
        const int sequences = int(_sequences.size());
        if (key == key::kBackspace) {
            escape();
            _last = nowMs;
            draw(nowMs);
            return;
        }
        // On a screen, only the keys that leave the scene's own are taken.
        if (_shown && key != key::kRight && key != key::kLeft && key != 'r' && key != key::kSpace)
            return;
        switch (key) {
        case key::kRight:
        case key::kLeft:
            _scene = (_scene + (key == key::kRight ? 1 : scenes - 1)) % scenes;
            openScene(nowMs);
            break;
        case key::kDown:
            _sequence = std::min(sequences - 1, _sequence + 1);
            break;
        case key::kUp:
            _sequence = std::max(0, _sequence - 1);
            break;
        case key::kPageDown:
            _sequence = std::min(sequences - 1, _sequence + 10);
            break;
        case key::kPageUp:
            _sequence = std::max(0, _sequence - 10);
            break;
        case key::kReturn:
            runSequence();
            break;
        case key::kSpace:
            _paused = !_paused;
            setPaused(_paused);
            break;
        case 'r':
            openScene(nowMs);
            break;
        case 'a':
            runNumbered(_player.layout().firstArrival, "first arrival");
            break;
        case 'f':
            runNumbered(_player.layout().fright, "fright");
            break;
        case 'i':
            holdNext();
            break;
        case 's':
            if (!_error.empty())
                break;
            _held.reset();
            _player.setHelping(false);
            if (_player.snackHeld()) {
                _player.dropSnack();
                _note = "the Snack put back";
            } else {
                _note = _player.takeSnack() ? "holds a Scooby Snack, of " + std::to_string(_player.variable(0))
                                            : std::string("no Scooby Snacks");
                takeWhatStarted();
            }
            break;
        case 'h':
            if (!_error.empty())
                break;
            _held.reset();
            _player.dropSnack();
            _player.setHelping(!_player.helping());
            _note = _player.helping() ? "help: click what Scrappy is to say" : "help ends";
            break;
        case 'e':
        case 'x':
            byPlace(key == 'e');
            break;
        default:
            return;
        }
        _last = nowMs;
        draw(nowMs);
    }

    void update(uint64_t nowMs) override {
        // A long wait, as for a window dragged, isn't played through at once.
        const uint64_t step = std::min(nowMs - _last, kLongestStep);
        _last = nowMs;
        if (!_paused && _error.empty() && _shown) {
            _shown->advance(uint32_t(step));
            takeFromScreen();
        } else if (!_paused && _error.empty()) {
            _player.advance(uint32_t(step));
            takeWhatStarted();
        }
        if (nowMs - _drawn >= kDrawEvery)
            draw(nowMs);
    }

    std::string title() const override {
        const auto &entries = _data.scripts().entries();
        std::string out = "Jinx at the Sphinx scenes: " + entries[_scenes[size_t(_scene)]].name;
        if (!_sequences.empty())
            out += ", " + entries[_sequences[size_t(_sequence)]].name;
        return out;
    }

private:
    void openScene(uint64_t nowMs) {
        stopSounds();
        _shown.reset();
        _opened = true;
        _paused = false;
        _note.clear();
        _error.clear();
        _nextEntrance = _nextDeparture = 0;
        _held.reset();
        _last = nowMs;
        const size_t index = _scenes[size_t(_scene)];
        if (Error e = _player.open(_data.scripts(), index)) {
            _error = e.message;
            return;
        }
        if (const std::optional<uint32_t> place = placeOf(_data.scripts(), index))
            madePlace(*place);
        _player.setSounds([this](const ResourceRef &line) { return _data.lineSound(line); },
                          [this](const ResourceRef &film) { return _data.filmLength(film); });
        pickSequence(index);
    }

    // The sequence whose name is most like scene `index`'s, as the
    // sequences are named for the places they're run in.
    void pickSequence(size_t index) {
        const std::string &sceneName = _data.scripts().entries()[index].name;
        size_t best = 0;
        for (size_t s = 0; s < _sequences.size(); ++s) {
            const size_t n = alike(sceneName, _data.scripts().entries()[_sequences[s]].name);
            if (n > best) {
                best = n;
                _sequence = int(s);
            }
        }
    }

    void runSequence() {
        if (_sequences.empty() || !_error.empty())
            return;
        runEntry(_sequences[size_t(_sequence)]);
    }

    void runEntry(size_t entry) {
        stopSounds();
        _paused = false;
        const Error e = _player.run(
            entry, [this](const ResourceRef &line) { return _data.lineSound(line); },
            [this](const ResourceRef &film) { return _data.filmLength(film); });
        if (e)
            _note = e.message;
        takeWhatStarted();
    }

    // Holds the next of the items the scene's rules name, as used or had,
    // then none, so that a click can use one.
    void holdNext() {
        std::vector<uint32_t> items;
        for (const LogicStatement &l : _player.layout().logic)
            for (const LogicTerm &t : l.terms)
                if ((t.kind == 1 || t.kind == 6) && std::find(items.begin(), items.end(), t.value) == items.end())
                    items.push_back(t.value);
        std::sort(items.begin(), items.end());
        auto next = _held ? std::upper_bound(items.begin(), items.end(), *_held) : items.begin();
        _held.reset();
        if (next != items.end())
            _held = *next;
        _note = _held ? "holds item " + std::to_string(*_held) : std::string("holds nothing");
    }

    // Comes in from, or goes out to, the next of the places the scene has
    // sequences for, each in turn; the player picks the sequence, as the
    // flags it keeps say, as the game would.
    void byPlace(bool entrance) {
        if (!_error.empty())
            return;
        std::vector<uint32_t> places;
        for (const PlaceSequence &p : entrance ? _player.layout().entrances : _player.layout().departures)
            if (std::find(places.begin(), places.end(), p.place) == places.end())
                places.push_back(p.place);
        if (places.empty()) {
            _note = entrance ? "this scene has no entrances" : "this scene has no exits";
            return;
        }
        size_t &next = entrance ? _nextEntrance : _nextDeparture;
        const uint32_t place = places[next++ % places.size()];
        stopSounds();
        _paused = false;
        const bool played = entrance ? _player.arrive(place, false) : _player.leave(place, false);
        if (!played)
            _note = std::string("no sequence ") + (entrance ? "from" : "to") + " place " + std::to_string(place);
        takeWhatStarted();
    }

    // Runs the scene's sequence numbered `number`, as its first arrival
    // or fright names it, whatever the save or the roll would say.
    void runNumbered(const std::optional<uint32_t> &number, const char *what) {
        if (!_error.empty())
            return;
        if (!number) {
            _note = std::string("this scene has no ") + what;
            return;
        }
        for (const NumberedSequence &s : _player.layout().sequences)
            if (s.number == *number && s.entry >= 0) {
                runEntry(size_t(s.entry));
                return;
            }
        _note = "no sequence " + std::to_string(*number);
    }

    // Plays the lines and films the sequence has started, and keeps its last note.
    void takeWhatStarted() {
        for (std::string &n : _player.takeNotes())
            _note = std::move(n);
        for (const SceneLine &line : _player.takeLines()) {
            // A speaker's new line ends their last, but no one else's (0x441794).
            if (auto said = _voices.find(line.speaker); said != _voices.end()) {
                if (_mixer && said->second < _sounds.size())
                    _mixer->stop(_sounds[said->second]);
                _voices.erase(said);
            }
            auto sound = std::make_shared<audio::Sound>();
            const size_t before = _sounds.size();
            play(_data.decodeSound(line.line, *sound), sound, audio::SoundType::kSpeech, volume(kDialogVolume));
            if (_sounds.size() > before)
                _voices[line.speaker] = before;
        }
        for (const SceneMusic &change : _player.takeMusic())
            playMusic(change.music);
        for (const SceneFilm &film : _player.takeFilms()) {
            const FilmInfo *info = nullptr;
            std::vector<uint8_t> bytes;
            Error e = _data.readFilm(film.film, info, bytes);
            if (!e)
                e = _film.open(*info, std::move(bytes));
            if (e) {
                _note = e.message;
                continue;
            }
            // Tracks 0 and 1 are at Dialog's volume, 2 at Sound Effects', the rest at
            // Music's (0x434f40, 0x440ffe).
            const FilmTrackGains gains = {gain(kDialogVolume), gain(kDialogVolume), gain(kEffectsVolume),
                                          gain(kMusicVolume)};
            auto sound = std::make_shared<audio::Sound>();
            play(_data.decodeFilmSound(film.film, *sound, gains), sound, audio::SoundType::kEffects);
        }
        if (const std::optional<uint32_t> place = _player.takePlace())
            openPlace(*place);
    }

    // Opens the screen at `place`, or else the place's scene, if this page
    // plays it.
    void openPlace(uint32_t place) {
        if (place == kExitPlace) {
            endGame();
            return;
        }
        std::unique_ptr<ScreenPlayer> screen;
        Error e;
        if (place == kBoardPlace) {
            // Its jar goes back to the place it was opened from (0x45d340).
            auto board = std::make_unique<BoardPlayer>();
            e = board->open(_data.scripts(), _player, placeOf(_data.scripts(), _scenes[size_t(_scene)]),
                            [this](const ResourceRef &line) { return _data.lineSound(line); });
            screen = std::move(board);
        } else if (place == kDiaryPlace) {
            // Closed, it goes back to the place in variable 2 (0x449c29).
            auto diary = std::make_unique<DiaryPlayer>();
            e = diary->open(_data.scripts(), uint32_t(std::max(0, _player.variable(kScene))));
            screen = std::move(diary);
        } else if (place == kMapPlace) {
            auto map = std::make_unique<MapPlayer>();
            e = map->open(_data.scripts(), _player, std::nullopt);
            screen = std::move(map);
        } else if (place == kDoorPuzzlePlace) {
            auto door = std::make_unique<DoorPuzzlePlayer>();
            e = door->open(
                _data.scripts(), _player, _placesSeen.insert(place).second,
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(door);
        } else if (place == kBottleGamePlace) {
            auto bottles = std::make_unique<BottleGamePlayer>();
            e = bottles->open(
                _data.scripts(), _player, _placesSeen.insert(place).second,
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(bottles);
        } else if (place == kMiniComputerPlace) {
            auto computer = std::make_unique<MiniComputerPlayer>();
            e = computer->open(
                _data.scripts(), _player, _placesSeen.insert(place).second,
                [this](const ResourceRef &p) { return _data.picture(p); },
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(computer);
        } else if (place == kPrizeMachinePlace) {
            _placesSeen.insert(place);
            auto machine = std::make_unique<PrizeMachinePlayer>();
            e = machine->open(
                _data.scripts(), _player, [this](const ResourceRef &line) { return _data.lineSound(line); },
                _puzzleSeed++);
            screen = std::move(machine);
        } else if (place == kPulleyPuzzlePlace) {
            _placesSeen.insert(place);
            auto pulleys = std::make_unique<PulleyPuzzlePlayer>();
            e = pulleys->open(
                _data.scripts(), _player, [this](const ResourceRef &picture) { return _data.picture(picture); },
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(pulleys);
        } else if (place == kFruitStallPlace) {
            _placesSeen.insert(place);
            auto stall = std::make_unique<FruitStallPlayer>();
            e = stall->open(
                _data.scripts(), _player, [this](const ResourceRef &line) { return _data.lineSound(line); },
                _puzzleSeed++);
            screen = std::move(stall);
        } else if (place == kRugGamePlace) {
            auto rugs = std::make_unique<RugGamePlayer>();
            e = rugs->open(
                _data.scripts(), _player, _placesSeen.insert(place).second,
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(rugs);
        } else if (place == kMainMenuPlace) {
            auto menu = std::make_unique<MainMenuPlayer>();
            e = menu->open(_data.scripts(), _player, [this](const ResourceRef &line) { return _data.lineSound(line); });
            screen = std::move(menu);
        } else if (place == kLevelPlace) {
            auto levels = std::make_unique<LevelPlayer>();
            e = levels->open(
                _data.scripts(), _player, [this](const ResourceRef &line) { return _data.lineSound(line); },
                std::nullopt, _puzzleSeed++);
            screen = std::move(levels);
        } else if (place == kSoundPlace) {
            auto sound = std::make_unique<SoundPlayer>();
            e = sound->open(
                _data.scripts(), _player, [this](const ResourceRef &p) { return _data.picture(p); },
                [this](const ResourceRef &line) { return _data.lineSound(line); });
            screen = std::move(sound);
        } else if (place == kQuitPlace) {
            auto quit = std::make_unique<QuitPlayer>();
            e = quit->open(_data.scripts(), [this](const ResourceRef &line) { return _data.lineSound(line); });
            screen = std::move(quit);
        } else if (place == kSignInPlace) {
            auto signIn = std::make_unique<SignInPlayer>();
            e = signIn->open(
                _data.scripts(), _saves.empty() ? std::vector<SavedPlayer>{} : savedPlayers(_saves),
                !std::exchange(_signedInBefore, true), [this](const ResourceRef &p) { return _data.picture(p); },
                [this](const ResourceRef &line) { return _data.lineSound(line); }, _puzzleSeed++);
            screen = std::move(signIn);
        } else {
            (void)goToPlace(place, placeOf(_data.scripts(), _scenes[size_t(_scene)]));
            return;
        }
        if (e) {
            _note = e.message;
            return;
        }
        // The place behind the diary and the map is the screen as it was
        // left, toolbar and all, at half its brightness (0x402790, 0x43d020).
        _backdrop = {};
        if (!screen->background()) {
            if (Error d = _data.drawScene(_player.background(),
                                          _player.pieces([this](const ResourceRef &p) { return _data.picture(p); }),
                                          _backdrop))
                _note = d.message;
            for (size_t i = 0; i + 3 < _backdrop.rgba.size(); i += 4)
                for (size_t c = 0; c < 3; ++c)
                    _backdrop.rgba[i + c] = uint8_t(_backdrop.rgba[i + c] / 2);
        }
        stopSounds();
        _held.reset();
        _player.setHelping(false);
        _player.dropSnack();
        _shown = std::move(screen);
        _shownPlace = place;
        if (_shown->setsMusic()) {
            _player.setMusic(_shown->music());
            for (const SceneMusic &change : _player.takeMusic())
                playMusic(change.music);
        }
        _note = "place " + std::to_string(place);
        if (_mouseX >= 0)
            _shown->moveTo(_mouseX, _mouseY, [this](const ResourceRef &p) { return _data.picture(p); });
        takeFromScreen();
    }

    // The game's Escape: on a screen, the screen's; in help mode, out of
    // it, back to the state help came from (0x437130, 0x43e300).
    void escape() {
        if (!_error.empty())
            return;
        if (_shown) {
            _shown->escape();
            takeFromScreen();
        } else if (_player.leavingForMenu()) {
            _player.escape();
            takeWhatStarted();
        } else if (_player.helping()) {
            _player.escape();
            _note = "help ends";
        }
    }

    // Plays the screen's lines, each in place of the one before, and comes
    // back into the scene once it is left.
    void takeFromScreen() {
        for (std::string &n : _shown->takeNotes())
            _note = std::move(n);
        if (_shown->takeSilence())
            stopSounds();
        bool loaded = false;
        for (const SaveRequest &r : _shown->takeSaves())
            loaded = doSave(r) || loaded;
        for (const ResourceRef &line : _shown->takeLines()) {
            stopSounds();
            auto sound = std::make_shared<audio::Sound>();
            play(_data.decodeSound(line, *sound), sound, audio::SoundType::kSpeech, volume(kDialogVolume));
        }
        for (const ResourceRef &effect : _shown->takeSounds()) {
            auto sound = std::make_shared<audio::Sound>();
            play(_data.decodeSound(effect, *sound), sound, audio::SoundType::kEffects, volume(kEffectsVolume));
        }
        // The Music slider sets the music's volume as it moves (0x45ade0, 0x43d820).
        if (_mixer && _music != audio::kNoSound)
            _mixer->setVolume(_music, volume(kMusicVolume));
        if (!_shown->leaving())
            return;
        const std::optional<uint32_t> to = _shown->leavingTo();
        _shown.reset();
        stopSounds();
        if (to && *to == kExitPlace) {
            endGame();
            return;
        }
        // A menu goes to another, which the page opens as it opens any screen.
        if (to && isMenu(*to)) {
            openPlace(*to);
            return;
        }
        // A game loaded comes into its place from nowhere (0x437230).
        if (to && goToPlace(*to, loaded ? std::nullopt : std::optional<uint32_t>(_shownPlace)))
            return;
        // The game makes the place anew, come into from the screen's.
        const size_t index = _scenes[size_t(_scene)];
        if (Error e = _player.open(_data.scripts(), index)) {
            _error = e.message;
            return;
        }
        _player.setSounds([this](const ResourceRef &line) { return _data.lineSound(line); },
                          [this](const ResourceRef &film) { return _data.filmLength(film); });
        if (const std::optional<uint32_t> place = placeOf(_data.scripts(), index))
            madePlace(*place);
        _player.arrive(_shownPlace, false);
        if (!to)
            _note = "back from place " + std::to_string(_shownPlace);
        takeWhatStarted();
    }

    // Goes to `place`'s scene, as the game makes it for the game's state
    // now, and comes into it from `from`: on the first visit to the place,
    // as the save's scenes seen tell (formats/sav.md), its first arrival.
    // A place this page doesn't play, as a puzzle or a menu, is only noted.
    // @return Whether it went.
    bool goToPlace(uint32_t place, std::optional<uint32_t> from) {
        const int entry = placeScene(_data.scripts(), place, _player);
        const auto at = std::find(_scenes.begin(), _scenes.end(), size_t(entry));
        if (entry < 0 || at == _scenes.end()) {
            _note =
                "goes to place " + std::to_string(place) +
                (entry < 0 ? std::string(", which has no scene")
                           : ", " + _data.scripts().entries()[size_t(entry)].name + ", which this page doesn't play");
            return false;
        }
        stopSounds();
        _shown.reset();
        _held.reset();
        _nextEntrance = _nextDeparture = 0;
        _scene = int(at - _scenes.begin());
        if (Error e = _player.open(_data.scripts(), size_t(entry))) {
            _error = e.message;
            return true;
        }
        _player.setSounds([this](const ResourceRef &line) { return _data.lineSound(line); },
                          [this](const ResourceRef &film) { return _data.filmLength(film); });
        pickSequence(size_t(entry));
        const bool first = !_placesSeen.count(place);
        madePlace(place);
        _player.arrive(from, first);
        _note = "place " + std::to_string(place) + ", " + _data.scripts().entries()[size_t(entry)].name;
        takeWhatStarted();
        return true;
    }

    // The program ends at place 50; the page stops, until a scene is opened again.
    void endGame() {
        stopSounds();
        playMusic(std::nullopt);
        _player.setMusic(std::nullopt);
        (void)_player.takeMusic();
        _shown.reset();
        _error = "the game has ended, as the program does at place 50: R opens the scene again";
    }

    // A place the gang goes about in puts itself in variable 2 as it is
    // made, the place a save goes back to (0x436c8c); and it counts as seen.
    void madePlace(uint32_t place) {
        _player.setVariable(kScene, int32_t(place));
        _placesSeen.insert(place);
    }

    // Does what a screen asked with the saves, in the save folder, or else
    // notes it. @return Whether a save was loaded.
    bool doSave(const SaveRequest &r) {
        const ScriptFile &file = _data.scripts();
        const char *what = r.what == SaveRequest::kWrite  ? "writes"
                           : r.what == SaveRequest::kMake ? "makes"
                           : r.what == SaveRequest::kLoad ? "loads"
                                                          : "deletes";
        const std::string who = r.what == SaveRequest::kMake || r.what == SaveRequest::kLoad ? r.name : _playerName;
        if (r.what == SaveRequest::kMake) {
            // A new state, whose volumes start again too (0x43cc70).
            (void)loadGame(file, newSavedGame(r.name), _player, _placesSeen);
            _playerName = r.name;
        }
        if (who.empty())
            return false;
        _note = std::string(what) + " " + who + "'s save";
        if (_saves.empty()) {
            _note += ", but the page has no save folder";
            return false;
        }
        const std::filesystem::path path = savePath(_saves, who);
        if (r.what == SaveRequest::kLoad) {
            std::vector<uint8_t> bytes;
            SavedGame save;
            Error e = readFile(path, bytes) ? readSavedGame(bytes, save) : Error::fail("it can't be read");
            if (!e)
                e = loadGame(file, save, _player, _placesSeen);
            if (e) {
                _note += ": " + e.message;
                return false;
            }
            _playerName = r.name;
            return true;
        }
        if (r.what == SaveRequest::kDelete) {
            std::error_code ec;
            std::filesystem::remove(path, ec);
            _playerName.clear();
            return false;
        }
        SavedGame save;
        std::vector<uint8_t> bytes;
        std::error_code ec;
        Error e = saveGame(file, _player, who, _placesSeen, save);
        if (!e)
            e = writeSavedGame(save, bytes);
        std::filesystem::create_directories(_saves, ec);
        if (!e && !writeFile(path, bytes))
            e = Error::fail("it can't be written");
        if (e)
            _note += ": " + e.message;
        return false;
    }

    // Plays a sound, unless decoding it failed.
    void play(const Error &decoded, std::shared_ptr<audio::Sound> sound, audio::SoundType type,
              int loudness = audio::kMaxVolume) {
        if (decoded) {
            _note = decoded.message;
            return;
        }
        if (_mixer)
            _sounds.push_back(_mixer->play(std::move(sound), type, loudness));
    }

    // The mixer's volume for the player's volume variable `variable`. The game gives DirectSound
    // about 3,333 log10(v / 1,024) hundredths of a decibel (0x440ffe), which is (v / 1,024)^(5/3).
    int volume(uint32_t variable) const { return int(std::lround(audio::kMaxVolume * gain(variable))); }

    // The same as a share of the sound as recorded, 0 to 1.
    double gain(uint32_t variable) const {
        const double v = std::clamp(double(_player.variable(variable)), 0.0, kVolumeTop) / kVolumeTop;
        return maths::pow(v, 5.0 / 3.0);
    }

    void setPaused(bool paused) {
        if (!_mixer)
            return;
        for (audio::SoundHandle h : _sounds)
            if (_mixer->isPlaying(h))
                _mixer->setPaused(h, paused);
        if (_music != audio::kNoSound && _mixer->isPlaying(_music))
            _mixer->setPaused(_music, paused);
    }

    // The scene's music, looping, in place of what played; none stops it.
    // It plays on through the lines, the films and the screens.
    void playMusic(const std::optional<ResourceRef> &music) {
        if (!_mixer)
            return;
        if (_music != audio::kNoSound)
            _mixer->stop(_music);
        _music = audio::kNoSound;
        if (!music)
            return;
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = _data.decodeSound(*music, *sound)) {
            _note = e.message;
            return;
        }
        _music = _mixer->play(std::move(sound), audio::SoundType::kMusic, volume(kMusicVolume), 0, true);
    }

    // A cursor's sound plays while it is up (0x445d90, 0x445e80).
    void cursorChanged(const GameCursor &now) {
        _cursorShown = now.number;
        if (_mixer && _cursorSound != audio::kNoSound)
            _mixer->stop(_cursorSound);
        _cursorSound = audio::kNoSound;
        if (!now.sound || !_mixer)
            return;
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = _data.decodeSound(*now.sound, *sound)) {
            _note = e.message;
            return;
        }
        _cursorSound = _mixer->play(std::move(sound), audio::SoundType::kEffects, volume(kEffectsVolume));
    }

    void stopSounds() {
        if (_mixer)
            for (audio::SoundHandle h : _sounds)
                _mixer->stop(h);
        _sounds.clear();
        _voices.clear();
    }

    void draw(uint64_t nowMs) {
        _drawn = nowMs;
        fillRect(_screen, 0, 0, kPageW, kPictureH, {0, 0, 0});
        const ScriptFile &file = _data.scripts();
        std::string state = _error;
        if (_error.empty()) {
            if (_shown) {
                image::Image picture;
                Error e;
                if (const std::optional<ResourceRef> back = _shown->background()) {
                    e = _data.drawScene(*back, _shown->pieces(), picture);
                } else {
                    e = _data.drawOver(_backdrop, _shown->pieces(), picture);
                }
                if (e)
                    state = e.message;
                else
                    image::blit(_screen, picture, 0, 0);
            } else if (_player.film()) {
                if (Error e = _film.seek(_player.filmTime()))
                    state = e.message;
                if (_film.frame().w > 0)
                    image::blit(_screen, _film.frame(), 0, 0);
            } else {
                image::Image picture;
                if (Error e = _data.drawScene(_player.background(),
                                              _player.pieces([this](const ResourceRef &p) { return _data.picture(p); }),
                                              picture))
                    state = e.message;
                else
                    image::blit(_screen, picture, 0, 0);
            }
            if (state.empty())
                state =
                    _note.empty()
                        ? std::string("Enter: run the sequence   A: first arrival   E: entrance   X: exit   F: fright")
                        : _note;
        }
        if (_paused)
            state += "   [paused]";
        const std::string sequence =
            _sequences.empty() ? std::string("no sequences") : file.entries()[_sequences[size_t(_sequence)]].name;
        drawInfo(_screen,
                 file.entries()[_scenes[size_t(_scene)]].name + " " + std::to_string(_scene + 1) + "/" +
                     std::to_string(_scenes.size()) + "   " + sequence + " " + std::to_string(_sequence + 1) + "/" +
                     std::to_string(_sequences.size()),
                 state);
    }

    Surface &_screen;
    GameData &_data;
    audio::Mixer *_mixer;
    std::vector<size_t> _scenes;    // the entries that are scenes
    std::vector<size_t> _sequences; // the entries that are sequences
    int _scene = 0;
    int _sequence = 0;
    bool _opened = false; // a scene has been opened, so showing the page again goes on with it
    ScenePlayer _player;
    size_t _nextEntrance = 0; // the place E comes in from next, among the scene's
    size_t _nextDeparture = 0;
    std::optional<uint32_t> _held; // the item a click uses
    std::vector<GameCursor> _cursors;
    uint32_t _cursorShown = kNoCursor;
    audio::SoundHandle _cursorSound = audio::kNoSound;
    audio::SoundHandle _music = audio::kNoSound;
    std::map<std::pair<uint32_t, size_t>, Cursor> _cursorPictures; // by cursor and picture, made when first shown
    int _mouseX = -1;                                              // where the pointer is, or -1 before it has moved
    int _mouseY = -1;
    FilmPlayer _film;
    std::unique_ptr<ScreenPlayer> _shown; // the board, the diary, the map or a puzzle, in place of the scene
    uint32_t _puzzleSeed = 0;             // a new draw each time a puzzle opens
    uint32_t _shownPlace = 0;
    std::set<uint32_t> _placesSeen; // as the save's scenes seen
    std::filesystem::path _saves;   // the save folder, or none
    std::string _playerName;        // the player playing, whose save is written, or none
    bool _signedInBefore = false;   // the Sign In screen has been shown in this run
    image::Image _backdrop;         // the scene behind the screen, at half its brightness
    bool _paused = false;
    std::string _note;                       // what the sequence did last
    std::string _error;                      // why the scene can't be played, or that the game has ended
    std::vector<audio::SoundHandle> _sounds; // the lines and films playing
    std::map<uint16_t, size_t> _voices;      // in _sounds, each speaker's last line
    uint64_t _last = 0;                      // when the scene was last moved on
    uint64_t _drawn = 0;
};

} // namespace

std::unique_ptr<Page> makeScenePage(Surface &screen, GameData &data, audio::Mixer *mixer,
                                    const std::filesystem::path &saves) {
    return std::make_unique<ScenePage>(screen, data, mixer, saves);
}

} // namespace reluva::scoobydoo
