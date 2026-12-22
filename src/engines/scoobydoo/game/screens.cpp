// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Suspects and Clues board, the diary and the large map
// (docs/engines/scoobydoo/games/jinx/systems/screens.md).

#include "engines/scoobydoo/game/screens.h"
#include "engines/scoobydoo/game/progress.h"

#include <algorithm>

namespace reluva::scoobydoo {

namespace {

// The board's buttons (0x45d2c0): the jar, the posters from 1, and the
// six slots from 6, the treasure's last, on the post.
constexpr uint32_t kJar = 0;
constexpr uint32_t kFirstPoster = 1;
constexpr uint32_t kFirstSlot = 6;
constexpr size_t kSlots = 6;
// The save's (formats/sav.md): a clue found not yet looked at, the
// slots' clues found, from 67, the suspects met, from 73, and the
// treasure's clue found, which makes the board the finale's.
constexpr uint32_t kNewClueFlag = 66;
constexpr uint32_t kFirstFoundFlag = 67;
constexpr uint32_t kFirstMetFlag = 73;
constexpr uint32_t kFinaleFlag = 72;
// The suspect named, and the slots' clues, from 9 (0x45d43a, 0x45d919).
constexpr uint32_t kCulpritVariable = 8;
constexpr uint32_t kFirstClueVariable = 9;
// The places the jar goes to from the boat trip, and a poster at the finale (0x45d340, 0x45d453).
constexpr uint32_t kBoatTripPlace = 27;
constexpr uint32_t kDigSitePlace = 31;
constexpr uint32_t kFinalePlace = 6;
// Which of the large maps shows (0x44a33d).
constexpr uint32_t kMapVariable = 15;
// The diary's button that turns the page; any other closes it (0x449bc0).
constexpr uint32_t kTurnButton = 1;

bool covers(const ScenePiece &p, int x, int y, const ScreenPlayer::PictureOf &pictureOf, bool wholeBox = false) {
    const image::Image *picture = pictureOf ? pictureOf(p.picture) : nullptr;
    return picture && x >= p.x && y >= p.y && x < p.x + picture->w && y < p.y + picture->h &&
           (wholeBox || picture->pixel(x - p.x, y - p.y)[3] != 0);
}

} // namespace

std::vector<ScenePiece> ScreenPlayer::pieces() const {
    std::vector<ScenePiece> out;
    for (size_t i = 0; i < _buttons.size(); ++i) {
        const ScreenButton &b = _buttons[i];
        // State 2 while held, 1 while the pointer is over it, else 0 (0x431d30, 0x4346d0).
        const bool held = int(i) == _holding && int(i) == _over && b.pressed;
        const std::optional<ResourceRef> &picture = held ? b.pressed : int(i) == _over && b.hover ? b.hover : b.normal;
        if (_on[i] && picture && drawsButton(i))
            out.push_back({*picture, b.x, b.y, b.depth, "button " + std::to_string(b.id)});
    }
    for (std::vector<ScenePiece> more : {drawn(), shownOnly()})
        out.insert(out.end(), more.begin(), more.end());
    std::stable_sort(out.begin(), out.end(),
                     [](const ScenePiece &a, const ScenePiece &b) { return a.depth < b.depth; });
    return out;
}

int ScreenPlayer::buttonAt(int x, int y, const PictureOf &pictureOf) const {
    int best = -1;
    int bestDepth = -1;
    for (size_t i = 0; i < _buttons.size(); ++i) {
        const ScreenButton &b = _buttons[i];
        if (!_on[i])
            continue;
        const bool box = !b.normal && b.width > 0;
        const int depth = b.normal || box ? b.depth : -1;
        if (depth < bestDepth)
            continue;
        if (b.normal && !covers({*b.normal, b.x, b.y, b.depth, {}}, x, y, pictureOf, b.wholeBox))
            continue;
        if (box && (x < b.x || y < b.y || x >= b.x + b.width || y >= b.y + b.height))
            continue;
        best = int(i);
        bestDepth = depth;
    }
    if (best < 0)
        return -1;
    for (const ScenePiece &p : drawn())
        if (int(p.depth) >= bestDepth && covers(p, x, y, pictureOf))
            return -1;
    return best;
}

void ScreenPlayer::moveTo(int x, int y, const PictureOf &pictureOf) {
    pointAt(x, y, pictureOf);
    movedTo(x, y, pictureOf);
}

void ScreenPlayer::pointAt(int x, int y, const PictureOf &pictureOf) {
    _pointer = {int16_t(x), int16_t(y)};
    const int now = buttonAt(x, y, pictureOf);
    if (now != _over) {
        // Going off a button lets go of it: back on, the button held, it is only under the pointer (0x4346b0).
        if (_over == _holding)
            _holding = -1;
        _over = now;
        over(now);
    }
}

uint32_t ScreenPlayer::cursorAt(int x, int y, const PictureOf &pictureOf) const {
    if (_cursorHidden)
        return kNoCursor;
    if (const std::optional<uint32_t> all = cursorOverAll())
        return *all;
    const int b = buttonAt(x, y, pictureOf);
    return b < 0 ? cursorOffButtons(x, y) : _buttons[size_t(b)].cursor;
}

void ScreenPlayer::pressAt(int x, int y, const PictureOf &pictureOf) {
    // The press is no move: a slider's knob held from before is taken hold of again (0x4412c5).
    pointAt(x, y, pictureOf);
    _mouseDown = true;
    // Waiting for its line to end, a screen takes no clicks (0x434c1a).
    if (_leaving || _leaveAfter)
        return;
    if (_over >= 0)
        _holding = _over;
    else
        clickedOn(x, y, pictureOf);
}

void ScreenPlayer::releaseAt(int x, int y, const PictureOf &pictureOf) {
    moveTo(x, y, pictureOf);
    _mouseDown = false;
    const int held = std::exchange(_holding, -1);
    if (_leaving || _leaveAfter)
        return;
    if (held >= 0 && held == _over && _on[size_t(held)])
        clicked(size_t(held));
    releasedAt(x, y, pictureOf);
}

void ScreenPlayer::clickAt(int x, int y, const PictureOf &pictureOf) {
    pressAt(x, y, pictureOf);
    releaseAt(x, y, pictureOf);
}

void ScreenPlayer::say(const std::optional<ResourceRef> &line, uint32_t &length) {
    length = 0;
    if (!line)
        return;
    _lines.push_back(*line);
    if (_lineInfo)
        length = _lineInfo(*line).milliseconds;
}

void ScreenPlayer::leave(std::optional<uint32_t> to) {
    _leaving = true;
    _leavingTo = to;
    note(to ? "goes to place " + std::to_string(*to) : std::string("goes back"));
}

void ScreenPlayer::restart() {
    _leaving = false;
    _leavingTo.reset();
    _leaveAfter.reset();
    _leaveIn = 0;
    _over = _holding = -1;
    _mouseDown = false;
}

void ScreenPlayer::leaveAfter(const std::optional<ResourceRef> &line, std::optional<uint32_t> to) {
    say(line, _leaveIn);
    _leaveAfter = to;
    (void)waitToLeave(0);
}

bool ScreenPlayer::waitToLeave(uint32_t ms) {
    if (!_leaveAfter)
        return false;
    if (ms < _leaveIn) {
        _leaveIn -= ms;
        return true;
    }
    const std::optional<uint32_t> to = *_leaveAfter;
    _leaveAfter.reset();
    leave(to);
    return true;
}

std::vector<ResourceRef> ScreenPlayer::takeLines() {
    std::vector<ResourceRef> out;
    out.swap(_lines);
    return out;
}

std::vector<ResourceRef> ScreenPlayer::takeSounds() {
    std::vector<ResourceRef> out;
    out.swap(_sounds);
    return out;
}

std::vector<std::string> ScreenPlayer::takeNotes() {
    std::vector<std::string> out;
    out.swap(_notes);
    return out;
}

Error BoardPlayer::open(const ScriptFile &scripts, ScenePlayer &game, std::optional<uint32_t> from, LineInfo lineInfo) {
    if (Error e = readSuspectsAndClues(scripts, _board))
        return e;
    _game = &game;
    _from = from;
    _lineInfo = std::move(lineInfo);
    _buttons = _board.buttons;
    _on.assign(_buttons.size(), true);
    _finale = game.flag(kFinaleFlag);

    // A clue goes to the first slot whose variable names it (0x45d919).
    _slotClues.assign(kSlots, -1);
    for (size_t c = 0; c < _board.clues.size(); ++c)
        for (size_t s = 0; s < kSlots; ++s)
            if (uint32_t(game.variable(kFirstClueVariable + uint32_t(s))) == _board.clues[c].id) {
                if (_slotClues[s] < 0)
                    _slotClues[s] = int(c);
                break;
            }
    std::optional<size_t> lastSlot;
    for (size_t i = 0; i < _buttons.size(); ++i) {
        ScreenButton &b = _buttons[i];
        if (b.id == kJar) {
            _on[i] = !_finale; // 0x45e34e
        } else if (b.id < kFirstSlot) {
            // A suspect not yet met is the background's shadow (0x45d6eb).
            const auto s = std::find_if(_board.suspects.begin(), _board.suspects.end(),
                                        [&](const Suspect &x) { return x.button == b.id; });
            _on[i] = s != _board.suspects.end() && game.flag(kFirstMetFlag + s->number);
        } else if (b.id < kFirstSlot + kSlots) {
            // A slot shows its clue once found (0x45da82).
            const size_t slot = b.id - kFirstSlot;
            const int clue = _slotClues[slot];
            _on[i] = clue >= 0 && game.flag(kFirstFoundFlag + uint32_t(slot));
            if (_on[i]) {
                const Clue &c = _board.clues[size_t(clue)];
                b.normal = c.normal;
                b.hover = c.hover;
                b.pressed = c.pressed;
                lastSlot = i;
            }
        }
    }

    // The clue newly found is taken as the last slot shown, and said as a
    // click on it would say it once the line coming in ends (0x45dcf2,
    // 0x45ddff, 0x45e690); at the finale nothing clicks it.
    _newClue.reset();
    if (game.flag(kNewClueFlag) && lastSlot) {
        game.setFlag(kNewClueFlag, false);
        if (!_finale)
            _newClue = lastSlot;
    }
    sayLine(_finale ? _board.finaleLine : _board.enterLine);
    _idleLeft = _board.idleEvery;
    _nextIdle = 0;
    return {};
}

void BoardPlayer::sayLine(const std::optional<ResourceRef> &line) {
    say(line, _lineLeft);
}

void BoardPlayer::clicked(size_t index) {
    // A click's line takes the place of the clue to be said (0x435377).
    _newClue.reset();
    _idleLeft = _board.idleEvery; // 0x45d2e5
    const ScreenButton &b = _buttons[index];
    if (b.id == kJar) {
        leave(_from && *_from == kBoatTripPlace ? std::optional<uint32_t>(kDigSitePlace) : _from);
        return;
    }
    if (b.id >= kFirstSlot) {
        const int clue = _slotClues[b.id - kFirstSlot];
        if (clue >= 0)
            sayLine(_board.clues[size_t(clue)].line);
        return;
    }
    const auto s = std::find_if(_board.suspects.begin(), _board.suspects.end(),
                                [&](const Suspect &x) { return x.button == b.id; });
    if (s == _board.suspects.end())
        return;
    if (!_finale) {
        sayLine(s->line);
        return;
    }
    // The save is deleted as the culprit is named (0x43cdf0).
    _game->setVariable(kCulpritVariable, int32_t(s->number));
    ask(SaveRequest::kDelete);
    note("names suspect " + std::to_string(s->number));
    leave(kFinalePlace);
}

void BoardPlayer::over(int index) {
    _text.reset();
    if (index < 0 || _buttons[size_t(index)].id < kFirstSlot)
        return;
    const int clue = _slotClues[_buttons[size_t(index)].id - kFirstSlot];
    if (clue >= 0)
        _text = _board.clues[size_t(clue)].text; // 0x45e920, 0x45ebd0
}

std::vector<ScenePiece> BoardPlayer::shownOnly() const {
    if (_text)
        return {*_text};
    return {};
}

void BoardPlayer::advance(uint32_t ms) {
    if (leaving())
        return;
    if (_lineLeft > 0) {
        _lineLeft = ms >= _lineLeft ? 0 : _lineLeft - ms;
        if (_lineLeft == 0 && _newClue) {
            const size_t clue = *_newClue;
            clicked(clue);
        }
    }
    const std::vector<ResourceRef> &idle = _finale ? _board.finalIdleLines : _board.idleLines;
    if (_board.idleEvery == 0 || idle.empty())
        return;
    if (ms < _idleLeft) {
        _idleLeft -= ms;
        return;
    }
    // In turn, from the first (0x45d4c0).
    _idleLeft = _board.idleEvery;
    sayLine(idle[_nextIdle++ % idle.size()]);
}

Error DiaryPlayer::open(const ScriptFile &scripts, std::optional<uint32_t> from) {
    if (Error e = readDiary(scripts, _diary))
        return e;
    if (Error e = scripts.readAnimation(size_t(_diary.animation), _animation))
        return e;
    _from = from;
    _buttons = _diary.buttons;
    _on.assign(_buttons.size(), true);
    _book = std::make_unique<AnimationPlayer>(_animation);
    _page = 0;
    return _book->play(_diary.pages[0]); // 0x449da0
}

void DiaryPlayer::turn() {
    // Stopping the part stops the book's sounds with it (0x423db0, 0x406b45).
    silence();
    _page = (_page + 1) % _diary.pages.size(); // 0x44a690
    if (Error e = _book->play(_diary.pages[_page]))
        note(e.message);
}

void DiaryPlayer::clicked(size_t index) {
    if (_buttons[index].id == kTurnButton)
        turn();
    else
        leave(_from);
}

void DiaryPlayer::advance(uint32_t ms) {
    if (leaving())
        return;
    _book->advance(ms);
    // The part's held frame, with cue 0, is where the spread stays (0x449ccf).
    (void)_book->takeCues();
    uint32_t length = 0;
    for (const ResourceRef &s : _book->takeSounds())
        say(s, length);
}

std::vector<ScenePiece> DiaryPlayer::drawn() const {
    std::vector<ScenePiece> out;
    for (const ShownLayer &l : _book->shown())
        out.push_back({l.picture, l.x + _diary.x, l.y + _diary.y, _diary.depth, _animation.name});
    return out;
}

Error MapPlayer::open(const ScriptFile &scripts, const ScenePlayer &game, std::optional<uint32_t> from) {
    if (Error e = readLargeMap(scripts, _map))
        return e;
    _from = from;
    _buttons = _map.buttons;
    _on.assign(_buttons.size(), true);
    _shown.reset();
    const int32_t which = game.variable(kMapVariable);
    if (which >= 0 && size_t(which) < _map.maps.size())
        _shown = _map.maps[size_t(which)];
    else
        note("variable 15 is " + std::to_string(which) + ", which names no map");
    return {};
}

void MapPlayer::clicked(size_t /*index*/) {
    leave(_from); // 0x44a1d0
}

std::vector<ScenePiece> MapPlayer::drawn() const {
    if (_shown)
        return {*_shown};
    return {};
}

namespace {

// The save's: the door open (formats/sav.md).
constexpr uint32_t kDoorOpenFlag = 63;
constexpr uint32_t kPoinsettiaStone = 11;
// Buttons 5 and 6 leave (0x45c660); the wall's are numbered from 0 by place.
constexpr uint32_t kLeaveButton = 5;
constexpr uint32_t kOtherLeaveButton = 6;
constexpr uint16_t kGroupDepth = 201;
constexpr uint16_t kStoneDepth = 301;
constexpr uint32_t kGroupCursor = 100;

} // namespace

Error DoorPuzzlePlayer::open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo,
                             uint32_t seed) {
    _game = &game;
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(3), 0, 2));
    if (Error e = readDoorPuzzle(scripts, level, _puzzle))
        return e;
    // The sequence in took the stone; given back, it stays held if the puzzle is left unsolved (0x45b69c).
    game.setItem(kPoinsettiaStone, true);
    const size_t count = std::min<size_t>(
        {_puzzle.stoneShows, _puzzle.hieroglyphs.size(), _puzzle.places.size(), _puzzle.stoneOffsets.size()});
    // Drawn once, none twice, and kept (0x45b684 to 0x45b7f2).
    std::vector<uint32_t> kept = game.hieroglyphs();
    const bool keptFits = kept.size() == count && std::all_of(kept.begin(), kept.end(), [this](uint32_t row) {
                              return row < _puzzle.hieroglyphs.size();
                          });
    if (firstVisit || !keptFits) {
        std::vector<uint32_t> rows(_puzzle.hieroglyphs.size());
        for (uint32_t r = 0; r < rows.size(); ++r)
            rows[r] = r;
        std::shuffle(rows.begin(), rows.end(), _random);
        kept.assign(rows.begin(), rows.begin() + std::ptrdiff_t(count));
        game.setHieroglyphs(kept);
    }
    _drawn = kept;
    _atPlace.resize(count);
    for (size_t i = 0; i < count; ++i)
        _atPlace[i] = i;
    std::shuffle(_atPlace.begin(), _atPlace.end(), _random);

    _buttons = _puzzle.activity.buttons;
    _firstGroup = _buttons.size();
    for (size_t p = 0; p < count; ++p) {
        const Hieroglyph &g = _puzzle.hieroglyphs[_drawn[_atPlace[p]]];
        _buttons.push_back({uint32_t(p), kGroupDepth, _puzzle.places[p].x, _puzzle.places[p].y, g.normal, g.hover,
                            g.pressed, kGroupCursor});
    }
    _on.assign(_buttons.size(), true);
    _down.assign(count, false);
    say(_puzzle.firstLine, _saying);
    _intro = 0;
    return {};
}

void DoorPuzzlePlayer::advance(uint32_t ms) {
    while (ms > 0 && _intro < 2) {
        const uint32_t step = std::min(ms, _saying);
        _saying -= step;
        ms -= step;
        if (_saying > 0)
            break;
        // The second line once the first ends, then the player plays (0x45c0fa, 0x45c14a).
        if (++_intro == 1)
            say(_puzzle.secondLine, _saying);
    }
    _saying -= std::min(_saying, ms);
}

void DoorPuzzlePlayer::over(int index) {
    if (index >= int(_firstGroup) && !_down[size_t(index) - _firstGroup])
        sound(_puzzle.rollover);
}

void DoorPuzzlePlayer::letGo() {
    for (size_t p = 0; p + _firstGroup < _buttons.size(); ++p) {
        const Hieroglyph &g = _puzzle.hieroglyphs[_drawn[_atPlace[p]]];
        _buttons[_firstGroup + p].normal = g.normal;
        _buttons[_firstGroup + p].hover = g.hover;
        _down[p] = false;
    }
    _pressed = 0;
}

void DoorPuzzlePlayer::clicked(size_t index) {
    const uint32_t id = _buttons[index].id;
    if (index < _firstGroup) {
        if (id == kLeaveButton || id == kOtherLeaveButton)
            leave(_puzzle.activity.backTo);
        return;
    }
    if (!playing() || _pressed >= _drawn.size())
        return;
    const size_t place = index - _firstGroup;
    // A group pressed is turned off till all are let go (0x45b57d).
    if (_down[place])
        return;
    const Hieroglyph &g = _puzzle.hieroglyphs[_drawn[_atPlace[place]]];
    if (g.number != _puzzle.hieroglyphs[_drawn[_pressed]].number) {
        sound(_puzzle.wrong);
        letGo();
        if (!_puzzle.wrongLines.empty())
            say(_puzzle.wrongLines[std::uniform_int_distribution<size_t>(0, _puzzle.wrongLines.size() - 1)(_random)],
                _saying);
        note("group " + std::to_string(place) + " is wrong: every group let go");
        return;
    }
    sound(_puzzle.right);
    _buttons[index].normal = _buttons[index].hover = g.pressed;
    _down[place] = true;
    note("group " + std::to_string(place) + " pressed");
    if (++_pressed < _drawn.size())
        return;
    _game->setFlag(kDoorOpenFlag, true);
    _game->setItem(kPoinsettiaStone, false);
    note("flag " + std::to_string(kDoorOpenFlag) + " = 1, takes item " + std::to_string(kPoinsettiaStone));
    leave(_puzzle.activity.backTo);
}

std::vector<ScenePiece> DoorPuzzlePlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (size_t k = 0; k < _drawn.size() && k < _puzzle.stoneOffsets.size(); ++k)
        out.push_back({_puzzle.hieroglyphs[_drawn[k]].onStone, _puzzle.stone.x + _puzzle.stoneOffsets[k].x,
                       _puzzle.stone.y + _puzzle.stoneOffsets[k].y, kStoneDepth, "stone " + std::to_string(k)});
    return out;
}

namespace {

// The save's: the bottle game won (formats/sav.md).
constexpr uint32_t kBottleGameWonVariable = 21;
constexpr uint32_t kLevelVariable = 3;
// The jar's id, which has a line said before going (0x454bf0, 0x454dfb).
constexpr uint32_t kBottleJar = 7;
// A bottle's parts: standing, and struck (0x4541cc, 0x454c21).
constexpr uint16_t kBottleStands = 1;
constexpr uint16_t kBottleStruck = 137;
constexpr uint32_t kBottleCursor = 102;
// The game gives them no depth, so they keep their animation's first, 0
// (0x4066fb); the background is drawn under every piece all the same.
constexpr uint16_t kBottleDepth = 0;

} // namespace

Error BottleGamePlayer::open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo,
                             uint32_t seed) {
    _scene = &game;
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    if (Error e = readBottleGame(scripts, level, _game))
        return e;
    _animations.assign(_game.bottles.size(), {});
    for (size_t b = 0; b < _game.bottles.size(); ++b) {
        if (_game.bottles[b].animation < 0)
            return Error::fail("a bottle names no animation");
        if (Error e = scripts.readAnimation(size_t(_game.bottles[b].animation), _animations[b]))
            return e;
    }
    _players.clear();
    _buttons = _game.activity.buttons;
    _firstBottle = _buttons.size();
    for (size_t b = 0; b < _game.bottles.size(); ++b) {
        _players.emplace_back(_animations[b]);
        if (Error e = _players.back().play(kBottleStands))
            return e;
        // Standing, the bottle is the background's and the animation shows
        // nothing; it is clicked where its first picture shows when struck.
        ScreenButton button{
            _game.bottles[b].number, kBottleDepth, 0, 0, std::nullopt, std::nullopt, std::nullopt, kBottleCursor};
        for (const AnimationFrame &f : _animations[b].frames)
            for (const AnimationLayerChange &l : f.layers)
                if (!button.normal && l.shown && l.newPicture) {
                    button.normal = button.hover = l.picture;
                    button.x = l.x;
                    button.y = l.y;
                }
        _buttons.push_back(button);
    }
    _on.assign(_buttons.size(), true);
    _ringing.assign(_game.bottles.size(), 0);
    _cursorHidden = true;
    if (firstVisit)
        enter(State::kFirstLine);
    else
        enter(State::kSong);
    return {};
}

bool BottleGamePlayer::drawsButton(size_t index) const {
    return index < _firstBottle;
}

std::vector<ScenePiece> BottleGamePlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (size_t b = 0; b < _players.size(); ++b)
        for (const ShownLayer &l : _players[b].shown())
            out.push_back({l.picture, l.x, l.y, kBottleDepth, _animations[b].name});
    return out;
}

bool BottleGamePlayer::ringing() const {
    return std::any_of(_ringing.begin(), _ringing.end(), [](uint32_t left) { return left > 0; });
}

void BottleGamePlayer::strike(size_t bottle) {
    if (bottle >= _players.size())
        return;
    (void)_players[bottle].play(kBottleStruck);
    const std::optional<ResourceRef> &n = _game.bottles[bottle].note;
    sound(n);
    _ringing[bottle] = n && _lineInfo ? _lineInfo(*n).milliseconds : 0;
}

void BottleGamePlayer::enter(State state) {
    _state = state;
    switch (state) {
    case State::kFirstLine:
        say(_game.firstLine, _saying);
        break;
    case State::kSong:
        _cursorHidden = true;
        say(_game.song, _saying);
        break;
    case State::kShowing:
        // Struck by its number, as the bottle's place in the list (0x454c2c).
        _at = 0;
        if (_game.tune.empty())
            enter(State::kPlaying);
        else
            strike(_game.tune[0]);
        break;
    case State::kPlaying:
        _at = 0;
        _cursorHidden = false;
        note("the player strikes the bottles");
        break;
    case State::kRingingWrong:
        _cursorHidden = true;
        break;
    case State::kWrongLine:
        say(_game.wrongLine, _saying);
        break;
    case State::kRingingWon:
        _cursorHidden = true;
        if (_scene->variable(kBottleGameWonVariable) == 0) {
            _scene->setVariable(kBottleGameWonVariable, 1);
            note("variable " + std::to_string(kBottleGameWonVariable) + " = 1");
        }
        break;
    case State::kWinLine:
        say(_game.winLine, _saying);
        break;
    case State::kLeaveLine:
        _cursorHidden = true;
        if (!_game.leaveLines.empty())
            say(_game.leaveLines[std::uniform_int_distribution<size_t>(0, _game.leaveLines.size() - 1)(_random)],
                _saying);
        break;
    }
}

void BottleGamePlayer::advance(uint32_t ms) {
    // The game looks each frame for the line or the notes to have ended
    // (0x4545a0, 0x454c70); here each end is met as it comes.
    for (;;) {
        if (leaving())
            return;
        const bool waitsOnLine = _state == State::kFirstLine || _state == State::kSong || _state == State::kWrongLine ||
                                 _state == State::kWinLine || _state == State::kLeaveLine;
        const bool waitsOnBottles =
            _state == State::kShowing || _state == State::kRingingWrong || _state == State::kRingingWon;
        if (waitsOnLine && _saying == 0) {
            switch (_state) {
            case State::kFirstLine:
                enter(State::kSong);
                break;
            case State::kSong:
            case State::kWrongLine:
                enter(State::kShowing);
                break;
            default:
                leave(_game.activity.backTo);
                break;
            }
            continue;
        }
        if (waitsOnBottles && !ringing()) {
            if (_state == State::kShowing) {
                if (++_at < _game.tune.size())
                    strike(_game.tune[_at]);
                else
                    enter(State::kPlaying);
            } else {
                enter(_state == State::kRingingWrong ? State::kWrongLine : State::kWinLine);
            }
            continue;
        }
        if (ms == 0)
            return;
        uint32_t step = ms;
        if (waitsOnLine)
            step = std::min(step, _saying);
        for (uint32_t left : _ringing)
            if (left > 0)
                step = std::min(step, left);
        _saying -= std::min(_saying, step);
        for (uint32_t &left : _ringing)
            left -= std::min(left, step);
        for (AnimationPlayer &p : _players)
            p.advance(step);
        ms -= step;
    }
}

void BottleGamePlayer::escape() {
    if (leaving())
        return;
    switch (_state) {
    case State::kFirstLine:
    case State::kSong:
    case State::kWrongLine:
    case State::kWinLine:
    case State::kLeaveLine:
        // Cut short, the state goes on as at the line's end (0x454560, 0x455050).
        silence();
        _saying = 0;
        advance(0);
        break;
    case State::kShowing:
        break; // 0x454bf0
    default:
        leave(_game.activity.backTo); // 0x454dd7, 0x454520
        break;
    }
}

void BottleGamePlayer::clicked(size_t index) {
    const uint32_t id = _buttons[index].id;
    if (id == kBottleJar) {
        if (_state != State::kLeaveLine)
            enter(State::kLeaveLine);
        return;
    }
    if (_state != State::kPlaying || index < _firstBottle)
        return;
    strike(index - _firstBottle);
    // Right while it is the tune's next; the whole tune wins (0x454d8b to 0x454dc5).
    if (_at < _game.tune.size() && _game.tune[_at] == id) {
        note("bottle " + std::to_string(id) + " is right");
        if (++_at == _game.tune.size())
            enter(State::kRingingWon);
        return;
    }
    note("bottle " + std::to_string(id) + " is wrong");
    enter(State::kRingingWrong);
}

namespace {

constexpr uint32_t kMiniComputerWonVariable = 22;
constexpr size_t kLandmarksDrawn = 8;
// The buttons' ids: the boxes from 0, the landmark shown, the arrows,
// Test Data and the jar (0x452c5c).
constexpr uint32_t kLandmarkShown = 8;
constexpr uint32_t kLeftArrow = 9;
constexpr uint32_t kRightArrow = 10;
constexpr uint32_t kTestData = 11;
constexpr uint32_t kComputerJar = 12;
constexpr uint16_t kLandmarkDepth = 201;
constexpr uint16_t kHighlightDepth = 301;
// 30000 less 30 an update (0x4528e0), the updates 33 ms apart: in the
// hosted game the first idle line came 33.1 s after play began.
constexpr uint32_t kIdleEvery = 33000;

} // namespace

Error MiniComputerPlayer::open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit,
                               const PictureOf &pictureOf, LineInfo lineInfo, uint32_t seed) {
    _scene = &game;
    _pictureOf = pictureOf;
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    if (Error e = readMiniComputer(scripts, level, _game))
        return e;
    if (_game.landmarks.size() < kLandmarksDrawn || _game.boxes.size() < kLandmarksDrawn)
        return Error::fail("the mini computer has too few landmarks or boxes");
    // Eight of the ten, none twice, in the order drawn (0x451883 to 0x4519c2).
    std::vector<uint32_t> rows(_game.landmarks.size());
    for (uint32_t r = 0; r < rows.size(); ++r)
        rows[r] = r;
    std::shuffle(rows.begin(), rows.end(), _random);
    _drawn.assign(rows.begin(), rows.begin() + kLandmarksDrawn);
    // Ranked 0 to 7 in the order of the records' ranks (0x4519ce to 0x451a01).
    std::vector<size_t> byRank(kLandmarksDrawn);
    for (size_t i = 0; i < byRank.size(); ++i)
        byRank[i] = i;
    std::stable_sort(byRank.begin(), byRank.end(), [this](size_t a, size_t b) {
        return _game.landmarks[_drawn[a]].rank < _game.landmarks[_drawn[b]].rank;
    });
    _rank.assign(kLandmarksDrawn, 0);
    for (uint32_t k = 0; k < byRank.size(); ++k)
        _rank[byRank[k]] = k;
    _inBox.assign(kLandmarksDrawn, -1);
    _boxOf.assign(kLandmarksDrawn, -1);
    _locked.assign(kLandmarksDrawn, false);

    _buttons = _game.activity.buttons;
    _buttons.insert(_buttons.end(), _game.gameButtons.begin(), _game.gameButtons.end());
    _firstBox = _buttons.size();
    // A box is clicked on its highlight's picture, shown only with the pointer over it (0x4512f0, 0x451340).
    for (size_t b = 0; b < kLandmarksDrawn; ++b)
        _buttons.push_back({uint32_t(b), kHighlightDepth, _game.boxes[b].highlightAt.x, _game.boxes[b].highlightAt.y,
                            _game.highlight, _game.highlight, std::nullopt, kArrowCursor, true});
    _buttons.push_back({kLandmarkShown, kLandmarkDepth, 0, 0, std::nullopt, std::nullopt, std::nullopt, kPawCursor});
    _on.assign(_buttons.size(), true);
    _shown = 0;
    showLandmark();
    if (firstVisit) {
        enter(State::kComingIn);
        say(_game.firstLine, _saying);
    } else {
        enter(State::kPlaying);
    }
    return {};
}

// The landmark shown, centred on the screen's point (0x4522a0).
void MiniComputerPlayer::showLandmark() {
    ScreenButton &b = _buttons.back();
    const ResourceRef &picture = _game.landmarks[_drawn[_shown]].large;
    const image::Image *image = _pictureOf ? _pictureOf(picture) : nullptr;
    b.normal = b.hover = picture;
    b.x = _game.centre.x - (image ? image->w / 2 : 0);
    b.y = _game.centre.y - (image ? image->h / 2 : 0);
}

bool MiniComputerPlayer::drawsButton(size_t index) const {
    return index < _firstBox || index >= _firstBox + kLandmarksDrawn || int(index) == _over;
}

std::vector<ScenePiece> MiniComputerPlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (size_t b = 0; b < kLandmarksDrawn; ++b)
        if (_inBox[b] >= 0)
            out.push_back({_game.landmarks[_drawn[size_t(_inBox[b])]].small, _game.boxes[b].at.x, _game.boxes[b].at.y,
                           kLandmarkDepth, "box " + std::to_string(b)});
    return out;
}

std::optional<uint32_t> MiniComputerPlayer::cursorOverAll() const {
    if (_held)
        return _game.landmarks[_drawn[*_held]].cursor;
    return std::nullopt;
}

void MiniComputerPlayer::enter(State state) {
    _state = state;
    switch (state) {
    case State::kComingIn:
        _cursorHidden = true;
        break;
    case State::kPlaying:
    case State::kHolding:
        _cursorHidden = false;
        _idle = kIdleEvery;
        if (state == State::kHolding)
            sound(_game.pickUp);
        break;
    case State::kSolved:
        _cursorHidden = true;
        if (_scene->variable(kMiniComputerWonVariable) == 0) {
            _scene->setVariable(kMiniComputerWonVariable, 1);
            note("variable " + std::to_string(kMiniComputerWonVariable) + " = 1");
        }
        say(_game.solvedLine, _saying);
        break;
    case State::kQuitting:
        // On the lines' channel, so the state waits on it (0x452df9).
        say(_game.quit, _saying);
        break;
    }
}

void MiniComputerPlayer::advance(uint32_t ms) {
    if (leaving())
        return;
    if (_state == State::kPlaying || _state == State::kHolding) {
        _saying -= std::min(_saying, ms);
        while (ms > 0) {
            const uint32_t step = std::min(ms, _idle);
            _idle -= step;
            ms -= step;
            if (_idle > 0)
                break;
            // Played over whatever is said (0x4528e0).
            _idle = kIdleEvery;
            if (!_game.idleLines.empty())
                say(_game.idleLines[std::uniform_int_distribution<size_t>(0, _game.idleLines.size() - 1)(_random)],
                    _saying);
        }
        return;
    }
    _saying -= std::min(_saying, ms);
    if (_saying > 0)
        return;
    if (_state == State::kComingIn)
        enter(State::kPlaying);
    else
        leave(_game.activity.backTo);
}

void MiniComputerPlayer::escape() {
    if (leaving())
        return;
    // In play it leaves at once; else it cuts the line short (0x452690, 0x452640).
    if (playing()) {
        leave(_game.activity.backTo);
        return;
    }
    silence();
    _saying = 0;
    advance(0);
}

void MiniComputerPlayer::put(size_t box) {
    if (!_held || _locked[box])
        return;
    sound(_game.putDown);
    const size_t held = *_held;
    _held.reset();
    if (_boxOf[held] >= 0)
        _inBox[size_t(_boxOf[held])] = -1;
    // What was there is pushed right, past the locked boxes, till a box
    // is free or the walk comes back round (0x4521c1 to 0x452239).
    int carried = _inBox[box];
    _inBox[box] = int(held);
    _boxOf[held] = int(box);
    for (size_t at = (box + 1) % kLandmarksDrawn; carried >= 0 && at != box; at = (at + 1) % kLandmarksDrawn) {
        if (_locked[at])
            continue;
        std::swap(carried, _inBox[at]);
        _boxOf[size_t(_inBox[at])] = int(at);
    }
    if (carried >= 0)
        _boxOf[size_t(carried)] = -1;
    enter(State::kPlaying);
}

void MiniComputerPlayer::testData() {
    sound(_game.test);
    bool right = true;
    for (size_t b = 0; b < kLandmarksDrawn; ++b) {
        if (_inBox[b] < 0) {
            right = false;
        } else if (_rank[size_t(_inBox[b])] == b) {
            _locked[b] = true;
            _on[_firstBox + b] = false;
        } else {
            _boxOf[size_t(_inBox[b])] = -1;
            _inBox[b] = -1;
            right = false;
        }
    }
    if (right) {
        enter(State::kSolved);
        return;
    }
    note("the test fails: the wrong boxes emptied");
    if (!_game.wrongLines.empty())
        say(_game.wrongLines[std::uniform_int_distribution<size_t>(0, _game.wrongLines.size() - 1)(_random)], _saying);
    enter(State::kPlaying);
}

void MiniComputerPlayer::clicked(size_t index) {
    // In states 0 and 3 a screen-wide picture in front takes every click
    // (0x452847, 0x452d87).
    if (!playing())
        return;
    const uint32_t id = _buttons[index].id;
    _idle = kIdleEvery;
    if (id == kComputerJar && index < _firstBox) {
        enter(State::kQuitting);
        return;
    }
    const bool isBox = index >= _firstBox && index < _firstBox + kLandmarksDrawn;
    if (_state == State::kHolding) {
        if (isBox)
            put(id);
        return;
    }
    if (isBox) {
        if (_inBox[id] < 0 || _locked[id])
            return;
        _held = size_t(_inBox[id]);
        _boxOf[*_held] = -1;
        _inBox[id] = -1;
        enter(State::kHolding);
    } else if (id == kLandmarkShown) {
        if (_boxOf[_shown] >= 0 && _locked[size_t(_boxOf[_shown])])
            return;
        _held = _shown;
        enter(State::kHolding);
    } else if (id == kLeftArrow || id == kRightArrow) {
        _shown = (_shown + (id == kLeftArrow ? kLandmarksDrawn - 1 : 1)) % kLandmarksDrawn;
        sound(id == kLeftArrow ? _game.left : _game.right);
        showLandmark();
    } else if (id == kTestData) {
        testData();
    }
}

namespace {

constexpr uint32_t kRugGameWonVariable = 24;
// Joseph's line on coming in, the first time and later (0x4598e0, 0x45990c).
constexpr uint16_t kRugFirstLine = 663;
constexpr uint16_t kRugLaterLine = 664;
constexpr uint32_t kRugJar = 21;
// The rug's parts: hanging face down, turning over, turning back (0x45873c, 0x458a80, 0x458aa0).
constexpr uint16_t kRugHangs = 2;
constexpr uint16_t kRugTurnsOver = 152;
constexpr uint16_t kRugTurnsBack = 153;
// Its animation's cue as it lands on its pile (0x458a10).
constexpr uint16_t kRugLands = 5;
constexpr uint16_t kRugDepth = 301;
constexpr uint16_t kRopesDepth = 201;

} // namespace

Error RugGamePlayer::open(const ScriptFile &scripts, ScenePlayer &game, bool firstVisit, LineInfo lineInfo,
                          uint32_t seed) {
    _scene = &game;
    _lineInfo = std::move(lineInfo);
    std::mt19937 random(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    if (Error e = readRugGame(scripts, level, _game))
        return e;
    if (_game.piles.size() < 2 || _game.places.size() < 2 * _game.rugs.size())
        return Error::fail("the rug game has too few piles or places");
    _animations.assign(_game.rugs.size(), {});
    for (size_t r = 0; r < _game.rugs.size(); ++r) {
        if (_game.rugs[r].animation < 0)
            return Error::fail("a rug names no animation");
        if (Error e = scripts.readAnimation(size_t(_game.rugs[r].animation), _animations[r]))
            return e;
    }
    // Each rug of a pair takes a place left at random, none twice (0x458e80).
    std::vector<size_t> left(_game.places.size());
    for (size_t p = 0; p < left.size(); ++p)
        left[p] = p;
    _rugs.clear();
    for (size_t r = 0; r < _game.rugs.size(); ++r)
        for (size_t pile = 0; pile < 2; ++pile) {
            const size_t pick = std::uniform_int_distribution<size_t>(0, left.size() - 1)(random);
            OneRug &rug = _rugs.emplace_back();
            rug.row = r;
            rug.pile = pile;
            rug.at = _game.places[left[pick]];
            rug.depth = kRugDepth;
            rug.player = std::make_unique<AnimationPlayer>(_animations[r]);
            if (Error e = rug.player->play(kRugHangs))
                return e;
            left.erase(left.begin() + std::ptrdiff_t(pick));
        }
    // The piles start at the parts' own points (0x458e10).
    _pilesAt.assign(2, {});
    _pileDepths.assign(2, 0);

    _buttons = _game.activity.buttons;
    _firstRug = _buttons.size();
    for (size_t i = 0; i < _rugs.size(); ++i)
        _buttons.push_back({uint32_t(i), kRugDepth, 0, 0, std::nullopt, std::nullopt, std::nullopt, kPawCursor});
    _on.assign(_buttons.size(), true);
    showRugs();
    _cursorHidden = true;
    _state = State::kComingIn;
    say(ResourceRef{firstVisit ? kRugFirstLine : kRugLaterLine, 0}, _saying);
    return {};
}

bool RugGamePlayer::stopped(const OneRug &rug) const {
    return rug.player->finished() || rug.player->held();
}

void RugGamePlayer::turn(OneRug &rug, RugState state, uint16_t part) {
    rug.state = state;
    (void)rug.player->play(part);
}

// A rug's button is its first layer shown, where it is now; one with none shown takes no click.
void RugGamePlayer::showRugs() {
    for (size_t i = 0; i < _rugs.size(); ++i) {
        ScreenButton &b = _buttons[_firstRug + i];
        const std::vector<ShownLayer> layers = _rugs[i].player->shown();
        _on[_firstRug + i] = !layers.empty() && _rugs[i].state == RugState::kDown;
        if (layers.empty())
            continue;
        b.normal = b.hover = layers[0].picture;
        b.x = layers[0].x + _rugs[i].at.x;
        b.y = layers[0].y + _rugs[i].at.y;
        b.depth = _rugs[i].depth;
    }
}

bool RugGamePlayer::drawsButton(size_t index) const {
    return index < _firstRug;
}

std::vector<ScenePiece> RugGamePlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    if (_game.ropes)
        out.push_back({*_game.ropes, _game.ropesAt.x, _game.ropesAt.y, kRopesDepth, "ropes"});
    for (const OneRug &rug : _rugs)
        for (const ShownLayer &l : rug.player->shown())
            out.push_back({l.picture, l.x + rug.at.x, l.y + rug.at.y, rug.depth, _animations[rug.row].name});
    return out;
}

void RugGamePlayer::win() {
    if (_scene->variable(kRugGameWonVariable) == 0) {
        _scene->setVariable(kRugGameWonVariable, 1);
        note("variable " + std::to_string(kRugGameWonVariable) + " = 1");
    }
    leave(_game.activity.backTo);
}

void RugGamePlayer::advance(uint32_t ms) {
    // In steps, so a cue or a stop is met near when it comes.
    constexpr uint32_t kStep = 10;
    while (ms > 0 && !leaving()) {
        const uint32_t step = std::min(ms, kStep);
        ms -= step;
        if (_state == State::kComingIn) {
            _saying -= std::min(_saying, step);
            if (_saying == 0) {
                _state = State::kPlaying;
                _cursorHidden = false;
            }
        }
        for (OneRug &rug : _rugs) {
            rug.player->advance(step);
            for (const ResourceRef &s : rug.player->takeSounds())
                sound(s);
            for (const uint16_t cue : rug.player->takeCues()) {
                if (cue != kRugLands)
                    continue;
                // To its pile, the next landing a step further on, and in front (0x458a10).
                const RugPile &pile = _game.piles[rug.pile];
                rug.at = _pilesAt[rug.pile];
                _pilesAt[rug.pile].x = int16_t(_pilesAt[rug.pile].x - pile.step.x);
                _pilesAt[rug.pile].y = int16_t(_pilesAt[rug.pile].y - pile.step.y);
                rug.depth = _pileDepths[rug.pile]++;
            }
            if (rug.state == RugState::kTurningBack && stopped(rug))
                rug.state = RugState::kDown;
        }
        if (_state != State::kPlaying) {
            showRugs();
            continue;
        }
        // A pair is acted on once both have turned over (0x4599b9 to 0x459a05).
        for (size_t p = 0; p < _pending.size();) {
            OneRug &a = _rugs[_pending[p].first];
            OneRug &b = _rugs[_pending[p].second];
            if (!stopped(a) || !stopped(b)) {
                ++p;
                continue;
            }
            if (_game.rugs[a.row].pair == _game.rugs[b.row].pair) {
                turn(a, RugState::kMatched, _game.piles[a.pile].part);
                turn(b, RugState::kMatched, _game.piles[b.pile].part);
                note("a pair matched");
            } else {
                turn(a, RugState::kTurningBack, kRugTurnsBack);
                turn(b, RugState::kTurningBack, kRugTurnsBack);
            }
            _pending.erase(_pending.begin() + std::ptrdiff_t(p));
        }
        showRugs();
        const bool done = std::all_of(_rugs.begin(), _rugs.end(), [this](const OneRug &rug) {
            return rug.state == RugState::kMatched && stopped(rug);
        });
        if (done)
            win();
    }
}

void RugGamePlayer::escape() {
    if (leaving())
        return;
    // Event 20: the line skipped, or out (0x4594f0, 0x459970).
    if (_state == State::kComingIn) {
        silence();
        _saying = 0;
        _state = State::kPlaying;
        _cursorHidden = false;
        return;
    }
    leave(_game.activity.backTo);
}

void RugGamePlayer::clicked(size_t index) {
    // While the line plays, a picture over the whole screen takes the clicks,
    // the jar's too (0x4598b0).
    if (_state != State::kPlaying)
        return;
    if (index < _firstRug) {
        if (_buttons[index].id == kRugJar)
            leave(_game.activity.backTo);
        return;
    }
    const size_t i = index - _firstRug;
    OneRug &rug = _rugs[i];
    if (rug.state != RugState::kDown || _first == i)
        return;
    turn(rug, RugState::kTurning, kRugTurnsOver);
    if (!_first) {
        _first = i;
    } else {
        _pending.emplace_back(*_first, i);
        _first.reset();
    }
    showRugs();
}

namespace {

constexpr uint32_t kCoinItem = 3;
constexpr uint32_t kCoinCursor = 141; // the coin's own, 138 and its item (0x4578c0)
constexpr uint32_t kCoinSpentFlag = 89;
constexpr uint32_t kFirstPrizeFlag = 80; // 80 to 83, by window
constexpr uint32_t kScarabFlag = 84;
constexpr uint32_t kBrokenDownFlag = 85;
constexpr uint32_t kSnacksVariable = 0;
constexpr int32_t kSnacksWon = 6;
constexpr int32_t kMostSnacks = 99;
// What each prize's kind does (0x457d07, 0x457d39).
constexpr uint32_t kSnacksPrize = 0;
constexpr uint32_t kScarabPrize = 3;
// The buttons' events: the coin slot's box, Stop and the jar (0x4568e6).
constexpr uint32_t kSlotEvent = 0;
constexpr uint32_t kStopButton = 1;
constexpr uint32_t kMachineJar = 2;
constexpr uint32_t kNoCorner = 4;
constexpr uint16_t kSlotDepth = 32767;
constexpr uint16_t kWindowDepth = 201;
constexpr uint16_t kPrizeDepth = 1201;
// The scene gives the lights and the coin sign no depth, so they keep their visual's first, 0 (0x4066fb):
// only the prize's animation is given one (0x457087).
constexpr uint16_t kLightsDepth = 0;
// The game's updates come every 33 ms, each taking 30 from 30000: a
// line after 1000 updates with no event (0x457bf0).
constexpr uint32_t kIdleMs = 33000;

} // namespace

Error PrizeMachinePlayer::open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo, uint32_t seed) {
    _scene = &game;
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    if (Error e = readPrizeMachine(scripts, level, _game))
        return e;
    if (Error e = scripts.readAnimation(size_t(_game.lights), _lightsAnimation))
        return e;
    if (Error e = scripts.readAnimation(size_t(_game.coinSign), _signAnimation))
        return e;
    // Each window's prize, unless its flag says it was won; the sand
    // prize is one of two at random (0x4562b8 to 0x45687f).
    const bool sandburger = std::uniform_int_distribution<int>(0, 1)(_random) == 1;
    const MachinePrize *const byWindow[] = {&_game.scarab, &_game.burger,
                                            sandburger ? &_game.sandburger : &_game.statue, &_game.snacks};
    for (size_t w = 0; w < 4; ++w) {
        _windows[w].reset();
        if (game.flag(kFirstPrizeFlag + uint32_t(w)))
            continue;
        if (byWindow[w]->animation < 0)
            return Error::fail("a prize names no animation");
        if (Error e = scripts.readAnimation(size_t(byWindow[w]->animation), _prizeAnimations[w]))
            return e;
        _windows[w] = *byWindow[w];
    }
    _lights = std::make_unique<AnimationPlayer>(_lightsAnimation);
    _sign = std::make_unique<AnimationPlayer>(_signAnimation);
    _prize.reset();
    _lightsOn = _signOn = _frozen = false;
    _stopCovered = true;
    _state = State::kNoCoin;
    _at = kNoCorner;
    _saying = 0;

    _buttons = _game.activity.buttons;
    _stop = _buttons.size();
    for (size_t i = 0; i < _buttons.size(); ++i)
        if (_buttons[i].id == kStopButton)
            _stop = i;
    _slot = _buttons.size();
    ScreenButton slot;
    slot.id = kSlotEvent;
    slot.depth = kSlotDepth;
    slot.x = _game.slotFrom.x;
    slot.y = _game.slotFrom.y;
    slot.width = _game.slotTo.x - _game.slotFrom.x;
    slot.height = _game.slotTo.y - _game.slotFrom.y;
    _buttons.push_back(slot);
    _on.assign(_buttons.size(), true);
    // The coin held, it goes in; spent before, the game starts (0x4574d5).
    if (game.hasItem(kCoinItem))
        enter(State::kInsertCoin);
    else if (game.flag(kCoinSpentFlag))
        enter(State::kStarting);
    else
        enter(State::kNoCoin);
    return {};
}

void PrizeMachinePlayer::lights(uint16_t part) {
    _frozen = false;
    _lightsOn = !_lights->play(part);
}

bool PrizeMachinePlayer::lightsWait() const {
    return !_lightsOn || _frozen || _lights->finished() || _lights->held();
}

// While nobody plays, a part chosen at random each time one ends (0x457720).
void PrizeMachinePlayer::showAttract() {
    if (lightsWait())
        lights(_game.demos[std::uniform_int_distribution<size_t>(0, _game.demos.size() - 1)(_random)]);
}

// Leaving the coin state: the coin goes in (0x457900).
void PrizeMachinePlayer::coinIn() {
    _buttons[_slot].cursor = kArrowCursor;
    sound(_game.coinDrop);
    _signOn = !_sign->play(_game.coinIn);
    _scene->setItem(kCoinItem, false);
    _scene->setFlag(kCoinSpentFlag, true);
    note("item 3 taken, flag 89 set");
}

void PrizeMachinePlayer::enter(State state) {
    if (_state == State::kInsertCoin && state != State::kInsertCoin)
        coinIn();
    if (_state == State::kGettingPrize) {
        _cursorHidden = false;
        _prize.reset();
    }
    _state = state;
    if (state == State::kInstructions || state == State::kNoCoin || state == State::kMissed)
        _stopCovered = true;
    else if (state == State::kPlaying)
        _stopCovered = false;
    switch (state) {
    case State::kInstructions:
        // Everything covered, the pointer hidden, while Scooby says how to play (0x457780).
        _cursorHidden = true;
        say(_game.instructions, _saying);
        break;
    case State::kNoCoin:
        _buttons[_slot].cursor = kPawCursor;
        _signOn = !_sign->play(_game.coinBlinks);
        break;
    case State::kInsertCoin:
        _buttons[_slot].cursor = kCoinCursor;
        _signOn = !_sign->play(_game.coinBlinks);
        break;
    case State::kStarting:
        _cursorHidden = false;
        lights(_game.starting);
        break;
    case State::kPlaying:
        _idle = kIdleMs;
        _cursorHidden = false;
        break;
    case State::kMissed:
        sound(_game.lose);
        break;
    case State::kWon:
        if (!_windows[_at]) {
            enter(State::kMissed);
            return;
        }
        lights(_game.won);
        break;
    case State::kGettingPrize: {
        _cursorHidden = true;
        const MachinePrize prize = *_windows[_at];
        _scene->setFlag(kFirstPrizeFlag + _at, true);
        note("flag " + std::to_string(kFirstPrizeFlag + _at) + " set");
        _afterPrize = State::kStarting;
        if (prize.kind == kSnacksPrize) {
            _scene->setVariable(kSnacksVariable, std::min(_scene->variable(kSnacksVariable) + kSnacksWon, kMostSnacks));
            note("variable 0 = " + std::to_string(_scene->variable(kSnacksVariable)));
        } else if (prize.kind == kScarabPrize) {
            _scene->setFlag(kScarabFlag, true);
            note("flag 84 set");
            _afterPrize = State::kLeaving;
        }
        // All four won breaks the machine, the scarab's leaving or not (0x457d50).
        bool all = true;
        for (uint32_t w = 0; w < 4; ++w)
            all = all && _scene->flag(kFirstPrizeFlag + w);
        if (all)
            _afterPrize = State::kBreakingDown;
        _prize = std::make_unique<AnimationPlayer>(_prizeAnimations[_at]);
        if (_prize->play(1))
            (void)_prize->play(0);
        _windows[_at].reset();
        break;
    }
    case State::kBreakingDown:
        if (_stop < _buttons.size())
            _on[_stop] = false;
        _scene->setFlag(kBrokenDownFlag, true);
        note("flag 85 set");
        _cursorHidden = true;
        lights(_game.brokenDown);
        break;
    case State::kLeaving:
        _cursorHidden = false;
        leave(_game.activity.backTo);
        break;
    }
    if (_stop < _buttons.size())
        _buttons[_stop].cursor = _stopCovered ? kArrowCursor : kPawCursor;
}

void PrizeMachinePlayer::update(uint32_t ms) {
    switch (_state) {
    case State::kInstructions:
        showAttract();
        if (_saying == 0)
            enter(State::kStarting);
        break;
    case State::kNoCoin:
    case State::kInsertCoin:
        showAttract();
        break;
    case State::kStarting:
        if (lightsWait()) {
            // A way round at random each time (0x457a90).
            lights(std::uniform_int_distribution<int>(0, 1)(_random) == 0 ? _game.anticlockwise : _game.clockwise);
            enter(State::kPlaying);
        }
        break;
    case State::kPlaying:
        _idle -= std::min(_idle, ms);
        if (_idle == 0) {
            _idle = kIdleMs;
            say(_game.instructions, _saying);
        }
        break;
    case State::kMissed:
        if (_saying == 0)
            enter(State::kStarting);
        break;
    case State::kWon:
        if (_saying == 0)
            enter(State::kGettingPrize);
        break;
    case State::kGettingPrize:
        if (!_prize || _prize->finished() || _prize->held())
            enter(_afterPrize);
        break;
    case State::kBreakingDown:
        if (lightsWait())
            enter(State::kLeaving);
        break;
    case State::kLeaving:
        break;
    }
}

void PrizeMachinePlayer::advance(uint32_t ms) {
    constexpr uint32_t kStep = 10;
    while (ms > 0 && !leaving()) {
        const uint32_t step = std::min(ms, kStep);
        ms -= step;
        _saying -= std::min(_saying, step);
        if (_lightsOn && !_frozen) {
            _lights->advance(step);
            for (const ResourceRef &s : _lights->takeSounds())
                sound(s);
            // Cues 1 to 5 say where the light is: the corners, then none (0x456a06, 0x4299e0).
            for (const uint16_t cue : _lights->takeCues())
                if (cue >= 1 && cue <= 5)
                    _at = cue - 1u;
        }
        if (_signOn)
            _sign->advance(step);
        if (_prize) {
            _prize->advance(step);
            for (const ResourceRef &s : _prize->takeSounds())
                sound(s);
        }
        update(step);
    }
}

void PrizeMachinePlayer::escape() {
    if (leaving())
        return;
    // The game's event 3 (0x457570).
    switch (_state) {
    case State::kInstructions:
    case State::kInsertCoin:
    case State::kMissed:
    case State::kWon:
        silence();
        _saying = 0;
        break;
    case State::kGettingPrize:
        if (_prize)
            _prize.reset();
        break;
    case State::kPlaying:
        _idle = kIdleMs;
        [[fallthrough]];
    default:
        leave(_game.activity.backTo);
    }
}

void PrizeMachinePlayer::clicked(size_t index) {
    // A picture over the whole stage takes the clicks while Scooby
    // explains, a prize is given and the machine breaks (0x456d0b).
    if (leaving() || _cursorHidden)
        return;
    const uint32_t id = _buttons[index].id;
    if (_state == State::kPlaying)
        _idle = kIdleMs;
    if (index == _slot) {
        if (_state == State::kNoCoin && _saying == 0)
            say(_game.noCoin, _saying);
        else if (_state == State::kInsertCoin)
            enter(State::kInstructions);
        return;
    }
    if (id == kMachineJar) {
        leave(_game.activity.backTo);
        return;
    }
    if (id == kStopButton && _state == State::kPlaying && !_stopCovered) {
        sound(_game.stopHit);
        _frozen = true;
        enter(_at == kNoCorner ? State::kMissed : State::kWon);
    }
}

std::vector<ScenePiece> PrizeMachinePlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (const std::optional<MachinePrize> &w : _windows)
        if (w)
            out.push_back({w->picture, w->at.x, w->at.y, kWindowDepth, "prize"});
    const auto add = [&out](const AnimationPlayer &player, bool on, uint16_t depth, const std::string &from) {
        if (on)
            for (const ShownLayer &l : player.shown())
                out.push_back({l.picture, l.x, l.y, depth, from});
    };
    add(*_lights, _lightsOn, kLightsDepth, _lightsAnimation.name);
    add(*_sign, _signOn, kLightsDepth, _signAnimation.name);
    if (_prize)
        add(*_prize, true, kPrizeDepth, "prize won");
    return out;
}

namespace {

constexpr uint32_t kPulleyWonVariable = 23;
// Ishmael's parts: hanging, and his lines (0x447880, 0x4490d4, 0x447900, 0x449150, 0x448ef9).
constexpr uint16_t kIshmaelHangs = 2;
constexpr uint16_t kIshmaelTooHeavy = 94;
constexpr uint16_t kIshmaelFifthFish = 95;
constexpr uint16_t kIshmaelBalanced = 96;
constexpr uint16_t kIshmaelClimbsOut = 97;
constexpr uint16_t kIshmaelFirstHint = 241;
constexpr uint16_t kIshmaelHint = 242; // or the one after, at random
constexpr uint32_t kFishToALine = 5;
// The barrel's parts, hanging and moving between its three heights (0x446bbd, 0x446c2c to 0x446ef0).
constexpr uint16_t kBarrelHangs = 2;
constexpr uint16_t kBarrelLayer = 4;
constexpr uint16_t kCounterweightLayer = 83;
constexpr ScreenPoint kCounterweightLabel = {3, 19};
constexpr uint16_t kRopeHolds = 5; // the rope's layer Ishmael hangs from
constexpr uint16_t kNoPart = 65535;
constexpr uint16_t kBarrelDepth = 201;
constexpr uint16_t kRopeDepth = 301;
constexpr uint16_t kBasketDepth = 400;
constexpr uint16_t kRopeMaskDepth = 1101;
constexpr uint16_t kClothDepth = 1102;
// 30000 less 33 an update of 33 ms (0x448da0).
constexpr uint32_t kPulleyIdleMs = 30000;

} // namespace

Error PulleyPuzzlePlayer::open(const ScriptFile &scripts, ScenePlayer &game, PictureOf pictureOf, LineInfo lineInfo,
                               uint32_t seed) {
    _scene = &game;
    _pictureOf = std::move(pictureOf);
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    const uint32_t set = std::uniform_int_distribution<uint32_t>(0, 2)(_random);
    if (Error e = readPulleyPuzzle(scripts, level, set, _game))
        return e;
    if (Error e = scripts.readAnimation(size_t(_game.rope), _ropeAnimation))
        return e;
    if (Error e = scripts.readAnimation(size_t(_game.ishmael), _ishmaelAnimation))
        return e;
    _barrelAnimations.assign(_game.barrels.size(), {});
    _barrels.clear();
    for (size_t b = 0; b < _game.barrels.size(); ++b) {
        if (_game.barrels[b].animation < 0)
            return Error::fail("a barrel names no animation");
        if (Error e = scripts.readAnimation(size_t(_game.barrels[b].animation), _barrelAnimations[b]))
            return e;
    }
    for (size_t b = 0; b < _game.barrels.size(); ++b) {
        Barrel &barrel = _barrels.emplace_back();
        barrel.player = std::make_unique<AnimationPlayer>(_barrelAnimations[b]);
        if (Error e = barrel.player->play(kBarrelHangs))
            return e;
    }
    _fish.clear();
    _baskets.assign(_game.baskets.size(), {});
    for (size_t k = 0; k < _game.baskets.size(); ++k) {
        for (uint32_t n = 0; n < _game.baskets[k].count; ++n) {
            _baskets[k].push_back(_fish.size());
            _fish.push_back({k, true, {}, 0});
        }
        for (const size_t f : _baskets[k])
            placeInBasket(k, f);
    }
    _rope = std::make_unique<AnimationPlayer>(_ropeAnimation);
    _ishmael = std::make_unique<AnimationPlayer>(_ishmaelAnimation);
    if (Error e = _rope->play(kBarrelHangs))
        return e;
    if (Error e = _ishmael->play(kIshmaelHangs))
        return e;
    _ishmaelAt = {-10000, -10000};
    _ropeHoldsIshmael = true;
    _ropeMoving = false;
    _stage = 0;
    _held.reset();
    _firstHint = true;
    _putDown = 0;
    _buttons = _game.activity.buttons;
    _on.assign(_buttons.size(), true);
    // The line on coming in, the pointer hidden and the screen covered (0x448cf0).
    _state = State::kComingIn;
    _cursorHidden = true;
    say(_game.firstLine, _saying);
    return {};
}

std::optional<size_t> PulleyPuzzlePlayer::holding() const {
    if (!_held)
        return std::nullopt;
    return _fish[*_held].basket;
}

std::vector<size_t> PulleyPuzzlePlayer::inBarrel(size_t barrel) const {
    std::vector<size_t> out;
    for (const size_t f : _barrels[barrel].fish)
        out.push_back(_fish[f].basket);
    return out;
}

bool PulleyPuzzlePlayer::balanced(size_t barrel) const {
    return _barrels[barrel].hang == Hang::kBalanced;
}

std::optional<ShownLayer> PulleyPuzzlePlayer::layer(const Barrel &barrel, uint16_t index) const {
    for (const ShownLayer &l : barrel.player->shown())
        if (l.layer == index)
            return l;
    return std::nullopt;
}

// From the basket's first point by its step, by the fish's place in its
// list, the last given the first point; those taken out still count (0x446970).
void PulleyPuzzlePlayer::placeInBasket(size_t basket, size_t fish) {
    const FishBasket &b = _game.baskets[basket];
    const std::vector<size_t> &list = _baskets[basket];
    const size_t k = size_t(std::find(list.begin(), list.end(), fish) - list.begin());
    const int n = int(list.size() - 1 - k);
    _fish[fish].at = {int16_t(b.first.x + b.step.x * n), int16_t(b.first.y + b.step.y * n)};
    _fish[fish].depth = uint16_t(kBasketDepth + 1 + k);
}

// Each fish centred on and standing on the barrel's point for it, one
// above the last, in front of the barrel (0x447280).
void PulleyPuzzlePlayer::stackBarrel(Barrel &barrel) {
    const std::optional<ShownLayer> drum = layer(barrel, kBarrelLayer);
    if (!drum)
        return;
    const PulleyBarrel &b = _game.barrels[size_t(&barrel - _barrels.data())];
    for (size_t k = 0; k < barrel.fish.size(); ++k) {
        Fish &fish = _fish[barrel.fish[k]];
        const image::Image *picture = _pictureOf ? _pictureOf(_game.baskets[fish.basket].fish.picture) : nullptr;
        const int w = picture ? picture->w : 0;
        const int h = picture ? picture->h : 0;
        const int x = drum->x + b.firstFish.x + b.step.x * int(k);
        const int y = drum->y + b.firstFish.y + b.step.y * int(k);
        fish.at = {int16_t(x - w / 2), int16_t(y - h)};
        fish.depth = uint16_t(kBarrelDepth + 1 + k);
    }
}

void PulleyPuzzlePlayer::ishmael(uint16_t part) {
    // Each of his lines cuts off the one before (0x447880).
    (void)_ishmael->play(part);
}

void PulleyPuzzlePlayer::move(Barrel &barrel, Hang to, uint16_t part) {
    barrel.hang = Hang::kMoving;
    barrel.after = to;
    (void)barrel.player->play(part);
}

// After a fish in or out: the barrel moves to the height its fish give it.
void PulleyPuzzlePlayer::weighed(Barrel &barrel) {
    const float weight = _game.barrels[size_t(&barrel - _barrels.data())].weight;
    const Hang to = barrel.sum < weight ? Hang::kLight : barrel.sum == weight ? Hang::kBalanced : Hang::kHeavy;
    const Hang from = barrel.hang;
    if (to == from)
        return;
    // Light to heavy and to balanced; heavy to light and to balanced; balanced to light and to heavy.
    static constexpr uint16_t kParts[3][3] = {{0, 88, 89}, {90, 0, 91}, {92, 93, 0}};
    move(barrel, to, kParts[int(from)][int(to)]);
}

bool PulleyPuzzlePlayer::take(const PictureOf &pictureOf, int x, int y) {
    // The barrels are asked first, then the baskets (0x448222, 0x448f40).
    for (Barrel &barrel : _barrels) {
        if (barrel.hang == Hang::kMoving)
            continue;
        // Any fish under the point, not only the top one (0x447450).
        for (size_t k = 0; k < barrel.fish.size(); ++k) {
            const size_t f = barrel.fish[k];
            const PulleyFish &kind = _game.baskets[_fish[f].basket].fish;
            if (!covers({kind.picture, _fish[f].at.x, _fish[f].at.y, 0, {}}, x, y, pictureOf))
                continue;
            barrel.fish.erase(barrel.fish.begin() + std::ptrdiff_t(k));
            barrel.sum -= kind.weight;
            stackBarrel(barrel);
            weighed(barrel);
            _held = f;
            return true;
        }
    }
    for (size_t b = 0; b < _baskets.size(); ++b) {
        const FishBasket &basket = _game.baskets[b];
        if (!covers({basket.picture, basket.at.x, basket.at.y, 0, {}}, x, y, pictureOf))
            continue;
        for (const size_t f : _baskets[b])
            if (_fish[f].shown && covers({basket.fish.picture, _fish[f].at.x, _fish[f].at.y, 0, {}}, x, y, pictureOf)) {
                // It stays in the list, so the rest keep their places, a gap where it was (0x4468d0).
                _held = f;
                return true;
            }
    }
    return false;
}

bool PulleyPuzzlePlayer::put(const PictureOf &pictureOf, int x, int y) {
    const size_t f = *_held;
    const PulleyFish &kind = _game.baskets[_fish[f].basket].fish;
    // The first that takes a drop there is asked to take the fish (0x449020).
    for (Barrel &barrel : _barrels) {
        const std::optional<ShownLayer> drum = layer(barrel, kBarrelLayer);
        if (barrel.hang == Hang::kMoving || !drum || !covers({drum->picture, drum->x, drum->y, 0, {}}, x, y, pictureOf))
            continue;
        // A barrel heavier than its weight takes no more (0x447150).
        if (barrel.hang == Hang::kHeavy)
            return false;
        barrel.fish.push_back(f);
        barrel.sum += kind.weight;
        stackBarrel(barrel);
        weighed(barrel);
        return true;
    }
    for (size_t b = 0; b < _baskets.size(); ++b) {
        const FishBasket &basket = _game.baskets[b];
        // Only to its own basket, by its weight (0x446930).
        if (basket.weight != kind.weight || !covers({basket.picture, basket.at.x, basket.at.y, 0, {}}, x, y, pictureOf))
            continue;
        // Back to its own place, the list never left (0x446970).
        placeInBasket(b, f);
        return true;
    }
    return false;
}

void PulleyPuzzlePlayer::clickedOn(int x, int y, const PictureOf &pictureOf) {
    if (_state != State::kPlaying)
        return;
    _idle = kPulleyIdleMs;
    if (!_held) {
        if (!take(pictureOf, x, y))
            return;
        _fish[*_held].shown = false;
        sound(_game.baskets[_fish[*_held].basket].fish.taken);
        return;
    }
    const size_t f = *_held;
    if (!put(pictureOf, x, y))
        return;
    _fish[f].shown = true;
    _held.reset();
    sound(_game.baskets[_fish[f].basket].fish.putDown);
    // Every fifth fish put down, wherever, Ishmael has a line (0x4490a7).
    if (++_putDown == kFishToALine) {
        _putDown = 0;
        ishmael(kIshmaelFifthFish);
    }
}

void PulleyPuzzlePlayer::clicked(size_t /*index*/) {
    // The jar, under the cover while the lines and the climb play (0x43fe00).
    if (!_cursorHidden)
        leave(_game.activity.backTo);
}

// The rope goes a stage up for each barrel balanced more than it is at, and down for each fewer (0x448790).
void PulleyPuzzlePlayer::runRope() {
    if (_ropeMoving)
        return;
    const size_t level = size_t(
        std::count_if(_barrels.begin(), _barrels.end(), [](const Barrel &b) { return b.hang == Hang::kBalanced; }));
    const auto play = [this](const std::vector<uint16_t> &parts, size_t to) {
        if (_stage < parts.size() && parts[_stage] != kNoPart && !_rope->play(parts[_stage])) {
            _ropeMoving = true;
            _ropeTarget = to;
        }
    };
    if (level > _stage)
        play(_game.ropeUp, _stage + 1);
    else if (level < _stage)
        play(_game.ropeDown, _stage - 1);
}

void PulleyPuzzlePlayer::win() {
    if (_scene->variable(kPulleyWonVariable) == 0) {
        _scene->setVariable(kPulleyWonVariable, 1);
        note("variable " + std::to_string(kPulleyWonVariable) + " = 1");
    }
    // Solved, the gang go on to the boat trip, not back to the dock (0x448b80).
    leave(kBoatTripPlace);
}

void PulleyPuzzlePlayer::advance(uint32_t ms) {
    constexpr uint32_t kStep = 10;
    while (ms > 0 && !leaving()) {
        const uint32_t step = std::min(ms, kStep);
        ms -= step;
        _saying -= std::min(_saying, step);
        for (Barrel &barrel : _barrels) {
            barrel.player->advance(step);
            for (const ResourceRef &s : barrel.player->takeSounds())
                sound(s);
            // A move ends at its part's cue (0x447170).
            const bool cued = !barrel.player->takeCues().empty();
            if (barrel.hang == Hang::kMoving && cued) {
                barrel.hang = barrel.after;
                if (barrel.hang == Hang::kHeavy)
                    ishmael(kIshmaelTooHeavy);
                else if (barrel.hang == Hang::kBalanced)
                    ishmael(kIshmaelBalanced);
            }
            stackBarrel(barrel);
        }
        _rope->advance(step);
        for (const ResourceRef &s : _rope->takeSounds())
            sound(s);
        if (_ropeMoving && (_rope->finished() || _rope->held())) {
            _ropeMoving = false;
            _stage = _ropeTarget;
        }
        _ishmael->advance(step);
        for (const ResourceRef &s : _ishmael->takeSounds())
            sound(s);
        (void)_ishmael->takeCues();
        if (_ropeHoldsIshmael)
            for (const ShownLayer &l : _rope->shown())
                if (l.layer == kRopeHolds)
                    _ishmaelAt = {int16_t(l.x - _game.ishmaelBelow.x), int16_t(l.y - _game.ishmaelBelow.y)};

        const bool ishmaelDone = _ishmael->finished() || _ishmael->held();
        switch (_state) {
        case State::kComingIn:
            if (_saying == 0) {
                _state = State::kPlaying;
                _cursorHidden = false;
                _idle = kPulleyIdleMs;
            }
            break;
        case State::kPlaying:
            runRope();
            _idle -= std::min(_idle, step);
            if (_idle == 0) {
                _idle = kPulleyIdleMs;
                ishmael(_firstHint ? kIshmaelFirstHint
                                   : uint16_t(kIshmaelHint + std::uniform_int_distribution<int>(0, 1)(_random)));
                _firstHint = false;
            }
            if (std::all_of(_barrels.begin(), _barrels.end(),
                            [](const Barrel &b) { return b.hang == Hang::kBalanced; })) {
                _state = State::kBalanced;
                _cursorHidden = true;
            }
            break;
        case State::kBalanced:
            runRope();
            if (!_ropeMoving && _stage == _barrels.size() && ishmaelDone) {
                // He climbs out on his own, the rope no longer holding him (0x449150).
                _state = State::kClimbing;
                _ropeHoldsIshmael = false;
                _ishmaelAt = {0, 0};
                ishmael(kIshmaelClimbsOut);
            }
            break;
        case State::kClimbing:
            if (ishmaelDone)
                win();
            break;
        }
    }
}

void PulleyPuzzlePlayer::escape() {
    if (leaving())
        return;
    switch (_state) {
    case State::kComingIn:
        silence();
        _saying = 0;
        break;
    case State::kPlaying:
        leave(_game.activity.backTo);
        break;
    case State::kBalanced:
    case State::kClimbing:
        win();
        break;
    }
}

std::optional<uint32_t> PulleyPuzzlePlayer::cursorOverAll() const {
    if (_held)
        return _game.baskets[_fish[*_held].basket].fish.cursor;
    return std::nullopt;
}

std::vector<ScenePiece> PulleyPuzzlePlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (size_t b = 0; b < _barrels.size(); ++b) {
        for (const ShownLayer &l : _barrels[b].player->shown())
            out.push_back({l.picture, l.x, l.y, kBarrelDepth, _barrelAnimations[b].name});
        if (const std::optional<ShownLayer> weight = layer(_barrels[b], kCounterweightLayer))
            out.push_back({_game.barrels[b].label, weight->x + kCounterweightLabel.x, weight->y + kCounterweightLabel.y,
                           uint16_t(kBarrelDepth + 1), "counterweight"});
    }
    for (size_t k = 0; k < _game.baskets.size(); ++k) {
        const FishBasket &b = _game.baskets[k];
        out.push_back({b.picture, b.at.x, b.at.y, kBasketDepth, "basket"});
        out.push_back({b.mask, b.maskAt.x, b.maskAt.y, uint16_t(kBasketDepth + 2 + b.count), "basket"});
        out.push_back({b.label, b.labelAt.x, b.labelAt.y, uint16_t(kBasketDepth + 3 + b.count), "basket"});
    }
    for (const Fish &f : _fish)
        if (f.shown)
            out.push_back({_game.baskets[f.basket].fish.picture, f.at.x, f.at.y, f.depth, "fish"});
    for (const ShownLayer &l : _rope->shown())
        out.push_back({l.picture, l.x, l.y, kRopeDepth, _ropeAnimation.name});
    for (const ShownLayer &l : _ishmael->shown())
        out.push_back({l.picture, l.x + _ishmaelAt.x, l.y + _ishmaelAt.y, kRopeDepth, _ishmaelAnimation.name});
    out.push_back({_game.ropeMask, _game.ropeMaskAt.x, _game.ropeMaskAt.y, kRopeMaskDepth, "rope mask"});
    out.push_back({_game.cloth, _game.clothAt.x, _game.clothAt.y, kClothDepth, "cloth"});
    return out;
}

namespace {

// The crows' parts: flying in to throw, then away, the left crow's and the right's (0x44c311, 0x44c3e9).
constexpr uint16_t kLeftCrowFlies = 49;
constexpr uint16_t kLeftCrowLeaves = 50;
constexpr uint16_t kRightCrowFlies = 47;
constexpr uint16_t kRightCrowLeaves = 48;
// Scooby's: standing, walking left and right, each ending with cue 0 (0x44b340).
constexpr uint16_t kScoobyStands = 2;
constexpr uint16_t kScoobyWalksLeft = 60;
constexpr uint16_t kScoobyWalksRight = 61;
// A fruit's: spinning, and splatting with cue 1 at its end (0x44b5c0, 0x44b578, 0x44b5d0).
constexpr uint16_t kFruitSpins = 56;
constexpr uint16_t kFruitSplats = 57;
// A timer crow's: sitting, and flying off (0x44ba70, 0x44bad0).
constexpr uint16_t kTimerCrowSits = 2;
constexpr uint16_t kTimerCrowFlies = 62;
constexpr int kStageWidth = 640;
constexpr int kStageHeight = 480;

} // namespace

Error FruitStallPlayer::open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo, uint32_t seed) {
    _scene = &game;
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    const uint32_t level = uint32_t(std::clamp(game.variable(kLevelVariable), 0, 2));
    if (Error e = readFruitStall(scripts, level, _game))
        return e;
    const auto read = [&scripts](int index, ScriptAnimation &out) {
        return index < 0 ? Error::fail("the fruit stall names no animation")
                         : scripts.readAnimation(size_t(index), out);
    };
    if (Error e = read(_game.scooby.look.animation, _scoobyAnimation))
        return e;
    _fruitAnimations.assign(_game.fruit.size(), {});
    for (size_t f = 0; f < _game.fruit.size(); ++f)
        if (Error e = read(_game.fruit[f].look.animation, _fruitAnimations[f]))
            return e;
    if (Error e = read(_game.leftCrow.animation, _crowAnimation))
        return e;
    _timerCrows.clear();
    for (const PlacedAnimation &c : _game.timerCrows) {
        if (_timerCrows.empty())
            if (Error e = read(c.animation, _timerAnimation))
                return e;
        TimerCrow &crow = _timerCrows.emplace_back();
        crow.at = c;
        crow.player = std::make_unique<AnimationPlayer>(_timerAnimation);
        if (Error e = crow.player->play(kTimerCrowSits))
            return e;
    }
    _scooby = std::make_unique<AnimationPlayer>(_scoobyAnimation);
    if (Error e = _scooby->play(kScoobyStands))
        return e;
    _x = _game.scooby.look.at.x;
    _direction = _walk = 0;
    // The pointer starts at Scooby, so he stands till it moves (0x44c1e6).
    _pointer = _game.scooby.look.at;
    const uint16_t parts[2][2] = {{kLeftCrowFlies, kLeftCrowLeaves}, {kRightCrowFlies, kRightCrowLeaves}};
    for (size_t c = 0; c < 2; ++c) {
        _crows[c].player = std::make_unique<AnimationPlayer>(_crowAnimation);
        _crows[c].flight = parts[c][0];
        _crows[c].leaving = parts[c][1];
        _crows[c].direction = c == 0 ? 1 : -1;
        _crows[c].flying = false;
    }
    _fruit.clear();
    _nextFruit = _nextCrow = _nextLine = _nextSound = 0;
    _sinceTick = _sinceTimer = _saying = _sounding = 0;
    _buttons = _game.buttons;
    _on.assign(_buttons.size(), true);
    // The opening line; Scooby moves meanwhile, but no crow flies till it ends (0x44ccdb).
    _playing = false;
    say(_game.firstLine, _saying);
    if (_saying == 0)
        start();
    return {};
}

// The crows and the timer set going, the first crow on the next tick (0x44d750).
// An `InvisibleHotspot` over the top 100 rows gives the arrow (0x44ce33); below
// it the scene has no cursor, as the hosted game showed.
uint32_t FruitStallPlayer::cursorOffButtons(int /*x*/, int y) const {
    constexpr int kArrowBandBottom = 100;
    return y < kArrowBandBottom ? kArrowCursor : kNoCursor;
}

void FruitStallPlayer::start() {
    _playing = true;
    _sinceFlight = _game.flightGapMs + 1;
    _sinceTimer = 0;
}

std::vector<ScreenPoint> FruitStallPlayer::fruit() const {
    std::vector<ScreenPoint> out;
    for (const Fruit &f : _fruit)
        if (!f.done)
            out.push_back({int16_t(f.x), int16_t(f.y)});
    return out;
}

// Toward the pointer's x, walking a whole distance once set off (0x44b180).
void FruitStallPlayer::moveScooby(uint32_t ms) {
    const int width = _game.scooby.boxTo.x - _game.scooby.boxFrom.x;
    const int target = std::clamp(int(_pointer.x), 0, kStageWidth - width);
    if ((_direction > 0 && target < _x) || (_direction < 0 && target > _x))
        _walk = 0;
    const int step = int(std::lround(float(_direction) * _game.speed * float(ms)));
    const bool close = std::abs(target - _x) <= std::abs(step);
    if (_walk == 0) {
        if (!close && target != _x) {
            const int way = target > _x ? 1 : -1;
            _walk = std::abs(target - _x);
            if (_direction != way) {
                _direction = way;
                (void)_scooby->play(way > 0 ? kScoobyWalksRight : kScoobyWalksLeft);
            }
        } else if (_direction != 0) {
            _x = target;
            _direction = 0;
        }
        return;
    }
    _walk = std::max(0, _walk - std::abs(step));
    _x = std::clamp(_x + step, 0, kStageWidth - width);
}

void FruitStallPlayer::throwFruit(const Crow &crow) {
    const size_t row = _nextFruit;
    _nextFruit = (_nextFruit + 1) % _game.fruit.size();
    const Thrown &kind = _game.fruit[row];
    Fruit &f = _fruit.emplace_back();
    f.row = row;
    f.player = std::make_unique<AnimationPlayer>(_fruitAnimations[row]);
    const ScreenPoint from = crow.direction > 0 ? _game.throwRight : _game.throwLeft;
    f.x = from.x;
    f.y = from.y;
    // Both drawn each throw, both ends included (0x44ae16, 0x44add1).
    f.rising = float(std::uniform_int_distribution<int32_t>(kind.risingLeast, kind.risingMost)(_random));
    f.sideways = int(std::uniform_int_distribution<uint32_t>(kind.sidewaysLeast, kind.sidewaysMost)(_random));
    f.direction = crow.direction;
    f.floor = float(kStageHeight - (kind.boxTo.y - kind.boxFrom.y));
    (void)f.player->play(kFruitSpins);
}

// One more Snack, and a line and a sound for it, each if its channel is free (0x44d450 to 0x44d569).
void FruitStallPlayer::caught() {
    _scene->setVariable(0, std::min(_scene->variable(0) + 1, 99));
    note("variable 0 = " + std::to_string(_scene->variable(0)));
    if (_saying == 0 && !_game.catchLines.empty()) {
        say(_game.catchLines[_nextLine], _saying);
        _nextLine = (_nextLine + 1) % _game.catchLines.size();
    }
    if (_sounding == 0 && !_game.catchSounds.empty()) {
        const ResourceRef s = _game.catchSounds[_nextSound];
        sound(s);
        _sounding = _lineInfo ? _lineInfo(s).milliseconds : 0;
        _nextSound = (_nextSound + 1) % _game.catchSounds.size();
    }
}

// The first crow left on the ropes flies off; once it has, the next turn takes it away (0x44bad0).
void FruitStallPlayer::timer() {
    if (_timerCrows.empty())
        return;
    TimerCrow &first = _timerCrows.front();
    if (!first.flown) {
        first.flown = true;
        (void)first.player->play(kTimerCrowFlies);
        return;
    }
    _timerCrows.erase(_timerCrows.begin());
    if (_timerCrows.empty())
        leave(_game.backTo);
}

void FruitStallPlayer::tick(uint32_t ms) {
    moveScooby(ms);
    const ScreenPoint at = scooby();
    const int left = at.x + _game.basketFrom.x;
    const int top = at.y + _game.basketFrom.y;
    const int right = at.x + _game.basketTo.x;
    const int bottom = at.y + _game.basketTo.y;
    const float t = float(ms) * 0.001f;
    for (Fruit &f : _fruit) {
        if (f.done)
            continue;
        const Thrown &kind = _game.fruit[f.row];
        if (!f.landed) {
            f.y += f.rising * t + _game.gravity * t * t / 2;
            f.rising += _game.gravity * t;
            f.x += float(f.sideways * f.direction);
            // Off the screen's sides it bounces, not held back that tick (0x44afc7).
            const int w = kind.boxTo.x - kind.boxFrom.x;
            if (f.x <= 0 || f.x >= float(kStageWidth - w))
                f.direction = -f.direction;
            if (f.y >= f.floor) {
                f.y = f.floor;
                f.rising = 0;
                f.landed = true;
                (void)f.player->play(kFruitSplats);
            }
        }
        // In the basket if their boxes overlap at all, flying or splatting (0x44d7f0, 0x44d830).
        const int fx = int(f.x);
        const int fy = int(f.y);
        const int fr = fx + kind.boxTo.x - kind.boxFrom.x;
        const int fb = fy + kind.boxTo.y - kind.boxFrom.y;
        if (fx < right && left < fr && fy < bottom && top < fb) {
            f.done = true;
            caught();
        }
    }
    // One fruit done is taken away a tick (0x44d36f).
    for (auto it = _fruit.begin(); it != _fruit.end(); ++it)
        if (it->done) {
            _fruit.erase(it);
            break;
        }
    if (!_playing)
        return;
    // The crows take turns, each when the other's flight is long enough ago (0x44d3b2).
    _sinceFlight += ms;
    Crow &crow = _crows[_nextCrow];
    if (!crow.flying && _sinceFlight > _game.flightGapMs) {
        crow.flying = !crow.player->play(crow.flight);
        _sinceFlight = 0;
        _nextCrow = (_nextCrow + 1) % 2;
    }
    _sinceTimer += ms;
    if (_sinceTimer >= _game.timerMs && _game.timerMs > 0) {
        _sinceTimer -= _game.timerMs;
        timer();
    }
}

void FruitStallPlayer::advance(uint32_t ms) {
    const uint32_t tickMs = std::max(_game.tickMs, 1u);
    while (ms > 0 && !leaving()) {
        const uint32_t step = std::min(ms, tickMs - _sinceTick);
        ms -= step;
        _sinceTick += step;
        if (_saying > 0) {
            _saying -= std::min(_saying, step);
            if (_saying == 0 && !_playing)
                start();
        }
        _sounding -= std::min(_sounding, step);
        _scooby->advance(step);
        for (const uint16_t cue : _scooby->takeCues())
            if (cue == 0)
                (void)_scooby->play(_direction > 0   ? kScoobyWalksRight
                                    : _direction < 0 ? kScoobyWalksLeft
                                                     : kScoobyStands);
        for (Crow &crow : _crows) {
            if (!crow.flying)
                continue;
            crow.player->advance(step);
            for (const ResourceRef &s : crow.player->takeSounds())
                sound(s);
            for (const uint16_t cue : crow.player->takeCues())
                if (cue == 0 && crow.player->mark() == crow.flight) {
                    throwFruit(crow);
                    (void)crow.player->play(crow.leaving);
                } else if (cue == 1) {
                    crow.flying = false;
                }
            if (crow.player->finished())
                crow.flying = false;
        }
        for (Fruit &f : _fruit) {
            f.player->advance(step);
            for (const ResourceRef &s : f.player->takeSounds())
                sound(s);
            for (const uint16_t cue : f.player->takeCues())
                if (cue == 0 && !f.landed)
                    (void)f.player->play(kFruitSpins);
                else if (cue == 1 && f.landed)
                    f.done = true;
        }
        for (TimerCrow &crow : _timerCrows) {
            crow.player->advance(step);
            for (const ResourceRef &s : crow.player->takeSounds())
                sound(s);
            for (const uint16_t cue : crow.player->takeCues())
                if (cue == 0 && !crow.flown)
                    (void)crow.player->play(kTimerCrowSits);
                else if (cue == 0)
                    crow.gone = true;
        }
        if (_sinceTick >= tickMs) {
            _sinceTick = 0;
            tick(tickMs);
        }
    }
}

void FruitStallPlayer::escape() {
    if (leaving())
        return;
    // Event 5: the line cut short and play started, or out (0x44d1e0).
    if (!_playing) {
        silence();
        _saying = 0;
        start();
        return;
    }
    leave(_game.backTo);
}

void FruitStallPlayer::clicked(size_t /*index*/) {
    // The jar, the only button, at any time (0x44bc00).
    leave(_game.backTo);
}

std::vector<ScenePiece> FruitStallPlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    const auto add = [&out](const AnimationPlayer &player, int x, int y, uint16_t depth, const std::string &from) {
        for (const ShownLayer &l : player.shown())
            out.push_back({l.picture, l.x + x, l.y + y, depth, from});
    };
    const ScreenPoint at = scooby();
    add(*_scooby, at.x, at.y, _game.scooby.look.depth, _scoobyAnimation.name);
    for (const Fruit &f : _fruit)
        if (!f.done)
            add(*f.player, int(f.x), int(f.y), _game.fruit[f.row].look.depth, _fruitAnimations[f.row].name);
    const PlacedAnimation *const crows[2] = {&_game.leftCrow, &_game.rightCrow};
    for (size_t c = 0; c < 2; ++c)
        if (_crows[c].flying)
            add(*_crows[c].player, crows[c]->at.x, crows[c]->at.y, crows[c]->depth, _crowAnimation.name);
    for (const TimerCrow &crow : _timerCrows)
        if (!crow.gone)
            add(*crow.player, crow.at.at.x, crow.at.at.y, crow.at.depth, _timerAnimation.name);
    out.push_back(_game.foreground);
    // The Snacks on the counter, at the counter's depth (0x44cc38).
    constexpr uint16_t kCounterDepth = 1201;
    const int snacks = std::clamp(_scene->variable(0), 0, 99);
    out.push_back({_game.digits[size_t(snacks / 10)], _game.tensAt.x, _game.tensAt.y, kCounterDepth, "counter"});
    out.push_back({_game.digits[size_t(snacks % 10)], _game.unitsAt.x, _game.unitsAt.y, kCounterDepth, "counter"});
    return out;
}

namespace {

// The main menu's buttons, and the places they go to (0x450b03 to 0x450b5c).
constexpr uint32_t kPlayButton = 0;
constexpr uint32_t kQuitButton = 1;
constexpr uint32_t kNewMysteryButton = 2;
constexpr uint32_t kSoundButton = 3;
constexpr uint32_t kLevelPlace = 3;
constexpr uint32_t kQuitPlace = 4;
constexpr uint32_t kSignInPlace = 5;
constexpr uint32_t kMainMenuPlace = 8;
constexpr uint32_t kSoundPlace = 9;
constexpr uint32_t kCampPlace = 12;
// The save's place it was left at (formats/sav.md).
constexpr uint32_t kPlaceVariable = 2;
// The volumes' variables, the music's first, and their sliders' range (0x45aa17).
constexpr uint32_t kFirstVolumeVariable = 4;
constexpr int kVolumeTop = 1024;
// Scooby's parts on the Quit screen (0x455c91, 0x455e40 to 0x455e80, 0x455920).
constexpr uint16_t kQuitWaiting = 2;
constexpr uint16_t kQuitOverNo = 145;
constexpr uint16_t kQuitOverYes = 146;
constexpr uint16_t kQuitYes = 147;
constexpr uint16_t kQuitNo = 148;
constexpr uint16_t kQuitDepth = 201;
// The Sign In screen's buttons (0x44f9d0): Play, Quit, the scroll's arrows,
// rubbing out and a space, then the letters from 6 to 41; 42, the space,
// has no button. A name is at most 10 letters (0x44e6fb).
constexpr uint32_t kUpButton = 2;
constexpr uint32_t kDownButton = 3;
constexpr uint32_t kRubOutButton = 4;
constexpr uint32_t kSpaceButton = 5;
constexpr uint32_t kFirstLetter = 6;
constexpr uint32_t kLastLetter = 1000;
constexpr uint32_t kSpace = 42;
constexpr size_t kLongestName = 10;

// The line said as the pointer comes over button `index`, or none.
std::optional<ResourceRef> overLine(const MenuScreen &menu, const std::vector<ScreenButton> &buttons, int index) {
    if (index >= 0)
        for (const auto &[id, line] : menu.overLines)
            if (id == buttons[size_t(index)].id)
                return line;
    return std::nullopt;
}

} // namespace

Error MainMenuPlayer::open(const ScriptFile &scripts, const ScenePlayer &game, LineInfo lineInfo) {
    restart();
    if (Error e = readMainMenu(scripts, _menu))
        return e;
    _game = &game;
    _lineInfo = std::move(lineInfo);
    _buttons = _menu.buttons;
    _on.assign(_buttons.size(), true);
    return {};
}

void MainMenuPlayer::over(int index) {
    uint32_t length = 0;
    say(overLine(_menu, _buttons, index), length);
}

void MainMenuPlayer::clicked(size_t index) {
    switch (_buttons[index].id) {
    case kPlayButton: {
        const int32_t place = _game->variable(kPlaceVariable);
        leave(place > 0 ? std::optional<uint32_t>(uint32_t(place)) : std::nullopt);
        break;
    }
    case kQuitButton:
        leave(kQuitPlace);
        break;
    case kNewMysteryButton:
        leave(kSignInPlace);
        break;
    case kSoundButton:
        leave(kSoundPlace);
        break;
    default:
        break;
    }
}

Error LevelPlayer::open(const ScriptFile &scripts, ScenePlayer &game, LineInfo lineInfo,
                        std::optional<uint32_t> culprit, uint32_t seed) {
    restart();
    if (Error e = readLevelScreen(scripts, _menu))
        return e;
    SuspectsAndClues board;
    _clues = readSuspectsAndClues(scripts, board) ? std::vector<Clue>{} : std::move(board.clues);
    _culprit = culprit;
    _seed = seed;
    _game = &game;
    _lineInfo = std::move(lineInfo);
    _buttons = _menu.buttons;
    _on.assign(_buttons.size(), true);
    return {};
}

void LevelPlayer::over(int index) {
    uint32_t length = 0;
    say(overLine(_menu, _buttons, index), length);
}

void LevelPlayer::clicked(size_t index) {
    const uint32_t level = _buttons[index].id;
    if (level > 2)
        return;
    _game->setVariable(kLevelVariable, int32_t(level));
    // The game state's slot 3 (0x44e2f8, 0x4013e0), then the save (0x43ced0).
    setUpMystery(*_game, _clues, _culprit, _seed);
    ask(SaveRequest::kWrite);
    note("level " + std::to_string(level) + ", the culprit " + std::to_string(_game->variable(kCulprit)));
    // The stage's first place of a mystery (0x403f70).
    leave(kCampPlace);
}

Error SoundPlayer::open(const ScriptFile &scripts, ScenePlayer &game, PictureOf pictureOf, LineInfo lineInfo) {
    restart();
    if (Error e = readSoundScreen(scripts, _screen))
        return e;
    _game = &game;
    _pictureOf = std::move(pictureOf);
    _lineInfo = std::move(lineInfo);
    _buttons = _screen.buttons;
    _on.assign(_buttons.size(), true);
    return {};
}

int SoundPlayer::knobAt(size_t slider) const {
    if (_sliding == slider)
        return _knobX;
    const Slider &s = _screen.sliders[slider];
    const int value = std::clamp(int(_game->variable(kFirstVolumeVariable + uint32_t(slider))), 0, kVolumeTop);
    return s.left + (s.right - s.left) * value / kVolumeTop;
}

std::vector<ScenePiece> SoundPlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (size_t s = 0; s < _screen.sliders.size(); ++s)
        out.push_back({_screen.sliders[s].knob, knobAt(s), _screen.sliders[s].y, _screen.sliders[s].depth, "slider"});
    return out;
}

void SoundPlayer::clicked(size_t /*index*/) {
    // The jar, its one button (0x45a7f2).
    leave(kMainMenuPlace);
}

bool SoundPlayer::onKnob(size_t slider, int x, int y, const PictureOf &pictureOf) const {
    const Slider &s = _screen.sliders[slider];
    return covers({s.knob, knobAt(slider), s.y, s.depth, {}}, x, y, pictureOf);
}

int SoundPlayer::valueAt(size_t slider, int x) const {
    const Slider &s = _screen.sliders[slider];
    if (s.right <= s.left)
        return 0;
    return std::clamp((x - s.left) * kVolumeTop / (s.right - s.left), 0, kVolumeTop);
}

void SoundPlayer::setValue(size_t slider, int value) {
    _game->setVariable(kFirstVolumeVariable + uint32_t(slider), value);
    // The music's moves the music's volume; the others sound at theirs (0x45ade0, 0x45ae20, 0x45ae70).
    if (slider == 0) {
        note("music volume " + std::to_string(value));
    } else if (slider == 1) {
        uint32_t length = 0;
        say(_screen.dialogLine, length);
    } else {
        sound(_screen.effectsSound);
    }
}

void SoundPlayer::clickedOn(int x, int y, const PictureOf &pictureOf) {
    // Only the knob takes the mouse, keeping where it was taken hold of (0x441230, 0x4333e0).
    for (size_t s = 0; s < _screen.sliders.size(); ++s) {
        if (!onKnob(s, x, y, pictureOf))
            continue;
        _knobX = knobAt(s);
        _grip = _knobX - x;
        _sliding = s;
        return;
    }
}

void SoundPlayer::movedTo(int x, int y, const PictureOf &pictureOf) {
    // The knob hears the mouse only while the pointer is on it, and going off it doesn't let go: the
    // release it missed is the next time the pointer is over it (0x4412b0, its slot 4 0x4412a0).
    if (!_sliding || !onKnob(*_sliding, x, y, pictureOf))
        return;
    if (!_mouseDown) {
        releasedAt(x, y, pictureOf);
        return;
    }
    const Slider &s = _screen.sliders[*_sliding];
    const int to = std::clamp(x + _grip, s.left, s.right);
    if (to == _knobX)
        return;
    _knobX = to;
    // Only the music's slider is told as its knob moves; the others are when it is let go (0x45a938,
    // 0x45aa47, 0x45ab88, as 0x433150 takes them).
    if (*_sliding == 0)
        setValue(0, valueAt(0, _knobX));
}

void SoundPlayer::releasedAt(int x, int y, const PictureOf &pictureOf) {
    if (!_sliding || !onKnob(*_sliding, x, y, pictureOf))
        return;
    const size_t s = *std::exchange(_sliding, std::nullopt);
    if (s != 0)
        setValue(s, valueAt(s, _knobX));
}

Error QuitPlayer::open(const ScriptFile &scripts, LineInfo lineInfo) {
    restart();
    if (Error e = readQuitScreen(scripts, _screen))
        return e;
    if (_screen.animation < 0)
        return Error::fail("the Quit screen has no Scooby");
    if (Error e = scripts.readAnimation(size_t(_screen.animation), _animation))
        return e;
    _lineInfo = std::move(lineInfo);
    _buttons = _screen.buttons;
    _on.assign(_buttons.size(), true);
    _answer.reset();
    _scooby = std::make_unique<AnimationPlayer>(_animation);
    return _scooby->play(kQuitWaiting);
}

void QuitPlayer::over(int index) {
    // Once one is clicked, his part plays to its end (0x455a27).
    if (_answer)
        return;
    uint16_t mark = kQuitWaiting;
    if (index >= 0)
        mark = _buttons[size_t(index)].id == 0 ? kQuitOverYes : kQuitOverNo;
    if (Error e = _scooby->play(mark))
        note(e.message);
}

void QuitPlayer::clicked(size_t index) {
    if (_answer)
        return;
    const uint32_t id = _buttons[index].id;
    if (id > 1)
        return;
    _answer = id == 0;
    if (Error e = _scooby->play(*_answer ? kQuitYes : kQuitNo))
        note(e.message);
}

void QuitPlayer::advance(uint32_t ms) {
    if (leaving())
        return;
    _scooby->advance(ms);
    uint32_t length = 0;
    for (const ResourceRef &s : _scooby->takeSounds())
        say(s, length);
    // Each answer's part ends in a cue, which calls on what the answer does (0x455ea0, 0x455de0, 0x455e10).
    if (_scooby->takeCues().empty() || !_answer)
        return;
    if (*_answer) {
        ask(SaveRequest::kWrite); // 0x455de0
        leave(_screen.exitTo);
    } else {
        leave(std::nullopt);
    }
}

std::vector<ScenePiece> QuitPlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    for (const ShownLayer &l : _scooby->shown())
        out.push_back({l.picture, l.x, l.y, kQuitDepth, _animation.name});
    return out;
}

// Windows' own for a double click, unless the player changed them: GetDoubleClickTime, SM_CXDOUBLECLK.
constexpr uint32_t kDoubleClickMs = 500;
constexpr int kDoubleClickDistance = 4;

Error SignInPlayer::open(const ScriptFile &scripts, std::vector<SavedPlayer> saved, bool firstOfRun,
                         PictureOf pictureOf, LineInfo lineInfo, uint32_t seed) {
    restart();
    _sincePress = UINT32_MAX;
    if (Error e = readSignInScreen(scripts, _screen))
        return e;
    _saved = std::move(saved);
    _firstOfRun = firstOfRun;
    _pictureOf = std::move(pictureOf);
    _lineInfo = std::move(lineInfo);
    _random.seed(seed);
    _buttons = _screen.buttons;
    _on.assign(_buttons.size(), true);
    _name.clear();
    _top = 0;
    _chosen = -1;
    _lineLeft = 0;
    showArrows();
    sayLine(_screen.introLine); // 0x44ece7
    _idleLeft = _screen.idleMs;
    return {};
}

void SignInPlayer::sayLine(const std::optional<ResourceRef> &line) {
    say(line, _lineLeft);
}

std::string SignInPlayer::name() const {
    std::string out;
    for (uint32_t letter : _name)
        for (const auto &[c, number] : _screen.letters)
            if (number == letter) {
                out += c;
                break;
            }
    return out;
}

std::vector<uint32_t> SignInPlayer::lettersOf(const std::string &name) const {
    std::vector<uint32_t> out;
    for (char c : name)
        for (const auto &[ch, number] : _screen.letters)
            if (ch == c) {
                out.push_back(number);
                break;
            }
    return out;
}

void SignInPlayer::type(uint32_t letter) {
    // 0x44e6e0: a space only after a letter, and rubbing out the last.
    const bool afterLetter = !_name.empty() && _name.back() != kSpace;
    if (letter >= kFirstLetter && letter <= kLastLetter && _name.size() < kLongestName &&
        (letter != kSpace || afterLetter))
        _name.push_back(letter);
    if (letter == kRubOutButton && !_name.empty())
        _name.pop_back();
    // The space's button doesn't look at the length, so a name can take an eleventh place with it.
    if (letter == kSpaceButton && afterLetter)
        _name.push_back(kSpace);
}

void SignInPlayer::choose(int row) {
    if (_top + row >= int(_saved.size()))
        return;
    _chosen = row;
    showArrows();
}

void SignInPlayer::showArrows() {
    // 0x44f860: an arrow is off where it can take the choice no further.
    const int count = int(_saved.size());
    const int rows = int(_screen.rows.size());
    const int end = std::min(_top + rows, count);
    bool up = true;
    bool down = true;
    if (_chosen >= 0 && _chosen < rows) {
        up = !(_top == 0 && _chosen == 0);
        down = !((end == count && _chosen == rows - 1) || (count < rows && _chosen == end - 1));
    } else {
        up = _top != 0;
        down = end != count;
    }
    for (size_t i = 0; i < _buttons.size(); ++i) {
        if (_buttons[i].id == kUpButton)
            _on[i] = up;
        if (_buttons[i].id == kDownButton)
            _on[i] = down;
    }
}

void SignInPlayer::play() {
    _idleLeft = _screen.idleMs;
    // The player playing until now has theirs written first (0x44ee70).
    ask(SaveRequest::kWrite);
    const std::vector<uint32_t> wanted = chosen() >= 0 ? lettersOf(_saved[size_t(chosen())].name) : _name;
    for (const SavedPlayer &p : _saved)
        if (lettersOf(p.name) == wanted) {
            ask(SaveRequest::kLoad, p.name);
            leaveAfter(_screen.playLine, p.place);
            return;
        }
    if (_name.empty()) {
        // Not over a line already being said (0x44eefd).
        if (_lineLeft == 0)
            sayLine(_screen.namePromptLine);
        return;
    }
    ask(SaveRequest::kMake, name());
    leaveAfter(_screen.playLine, kLevelPlace);
}

void SignInPlayer::clicked(size_t index) {
    const uint32_t id = _buttons[index].id;
    if ((id >= kFirstLetter && id <= kLastLetter) || id == kRubOutButton || id == kSpaceButton) {
        _idleLeft = _screen.idleMs;
        _chosen = -1;
        type(id);
        showArrows();
        sound(_screen.clickSound);
        return;
    }
    const int rows = int(_screen.rows.size());
    switch (id) {
    case 0:
        play();
        break;
    case 1:
        leaveAfter(_screen.quitLine, kQuitPlace);
        break;
    case kUpButton:
        if (_chosen >= 1 && _chosen < rows)
            --_chosen;
        else
            --_top;
        showArrows();
        break;
    case kDownButton:
        if (_chosen >= 0 && _chosen + 1 < rows)
            ++_chosen;
        else
            ++_top;
        showArrows();
        break;
    default:
        break;
    }
}

void SignInPlayer::clickedOn(int x, int y, const PictureOf &pictureOf) {
    for (size_t r = 0; r < _screen.rows.size(); ++r) {
        const ScrollRow &row = _screen.rows[r];
        if (!covers({row.highlight, row.highlightAt.x, row.highlightAt.y, 0, {}}, x, y, pictureOf, true))
            continue;
        // A press chooses the row (0x44fbd0); a double click, Windows' second press close by in time and
        // place, chooses it and plays (0x44fc60), as the row's handler takes the event's bit 0x80 that
        // WM_LBUTTONDBLCLK gives (0x434900, 0x410ec3).
        const bool twice = _sincePress <= kDoubleClickMs && std::abs(x - _pressedAt.x) <= kDoubleClickDistance &&
                           std::abs(y - _pressedAt.y) <= kDoubleClickDistance;
        // After a double click, the next press starts again, as Windows does.
        _sincePress = twice ? UINT32_MAX : 0;
        _pressedAt = {int16_t(x), int16_t(y)};
        choose(int(r));
        if (twice && _chosen == int(r))
            play();
        return;
    }
}

void SignInPlayer::advance(uint32_t ms) {
    if (_sincePress != UINT32_MAX)
        _sincePress = UINT32_MAX - _sincePress > ms ? _sincePress + ms : UINT32_MAX;
    if (leaving() || waitToLeave(ms))
        return;
    _lineLeft = ms < _lineLeft ? _lineLeft - ms : 0;
    if (ms < _idleLeft) {
        _idleLeft -= ms;
        return;
    }
    _idleLeft = _screen.idleMs;
    // 0x44fd10: with a name, the prompt to go on; else one of two drawn.
    if (!_name.empty())
        sayLine(_screen.donePromptLine);
    else if (std::uniform_int_distribution<int>(0, 1)(_random) == 0)
        sayLine(_screen.namePromptLine);
    else
        sayLine(_saved.empty() ? _screen.introLine : _screen.savedGameLine);
}

void SignInPlayer::write(const TextDisplay &text, const std::vector<std::pair<uint32_t, ResourceRef>> &font,
                         const std::vector<uint32_t> &letters, std::vector<ScenePiece> &out) const {
    // Each letter after the one before, by its picture's width (0x432440).
    int x = text.x;
    for (uint32_t letter : letters) {
        const auto at = std::find_if(font.begin(), font.end(), [letter](const auto &f) { return f.first == letter; });
        if (at == font.end())
            continue;
        out.push_back({at->second, x, text.y, text.depth, "text"});
        const image::Image *picture = _pictureOf ? _pictureOf(at->second) : nullptr;
        x += picture ? picture->w : 0;
    }
}

std::vector<ScenePiece> SignInPlayer::shownOnly() const {
    std::vector<ScenePiece> out;
    write(_screen.name, _screen.name.font, _name, out);
    for (size_t r = 0; r < _screen.rows.size(); ++r) {
        const size_t p = size_t(_top) + r;
        if (_top < 0 || p >= _saved.size())
            continue;
        const ScrollRow &row = _screen.rows[r];
        const bool chosen = int(r) == _chosen;
        if (chosen)
            out.push_back({row.highlight, row.highlightAt.x, row.highlightAt.y, row.text.depth, "chosen"});
        write(row.text, chosen ? row.highlightFont : row.text.font, lettersOf(_saved[p].name), out);
    }
    return out;
}

} // namespace reluva::scoobydoo
