// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool awe game-run -solve and -play: a player that looks for a way
// through the game, and plays a way found back. See
// docs/engines/awe/games/motoe/systems/acts.md ("Finding a playthrough").
//
// A playthrough is a list of what a player does, one a line:
//
//   new                                   a new game, at the main menu
//   click|<scene>|<object>|<n>|<choices>  the n-th clickable of that name clicked
//   use|<scene>|<object>|<n>|<choices>|<item>
//   combine|<scene>|||<choices>|<item>+<item>...
//   flip|<scene>|||<choices>|<item>       an item's back looked at
//   read|<scene>|||<choices>|<document>  a notebook document read (euts: its Event)
//   examine|<scene>|||<choices>|<item>+...  items examined in the game's own inventory (attwn's tray)
//   wait|<scene>|<seconds>||              time let pass (attwn's timer, stopped otherwise in the tools)
//   decombine|<scene>|||<choices>|<item>  an item taken apart
//   travel|<scene>|<car>||<choices>       the bar's car (1 baggage .. 5 Athens); euts's drop-down's
//                                         slot (1 the portrait, 4 the stopwatch)
//   compare|<scene>|||<choices>|<card>+<card>  two fingerprint cards under the magnifier
//   solve|<scene>|<puzzle>||<choices>     the puzzle screen's inputs that solve it
//   run|<scene>|<script>||<choices>       a script run (not a player's: for looking into things)
//   start||<act or slotN>|                an act started, or a developers' save loaded
//
// A seventh field, "<object>#<n>", clicks that object as soon as it can
// be clicked while what the action started still runs (the game lets a
// click in between a script's "unlock" and "lock"); an eighth, a number
// of seconds let pass first (attwn's timer).
//
// <choices> are the dialogue's choices taken while it ran ("2.1.1": the
// second offered, then the first...); past them, the choice taken least
// in that action. Each action is followed by the game running till it
// settles.

#include "engines/awe/tools/tools.h"
#include "engines/awe/games.h"

#include "backends/platform/sdl3/sdl_system.h"
#include "common/archive.h"
#include "common/fs.h"
#include "audio/mixer.h"
#include "engines/awe/game/story.h"
#include "engines/awe/game/scene_page.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <queue>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace reluva::awe {

namespace {

struct Action {
    std::string kind;
    std::string scene;
    std::string target;
    std::string item;
    int n = 0;
    std::vector<int> choices; // taken (or to take) at each choice
    std::vector<int> offered; // how many there were at each (not written)
    std::string then;         // clicked while it runs ("name#n")
    int wait = 0;             // seconds let pass first (GameState::clock)
};

std::vector<std::string> split(const std::string &s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

std::string toLine(const Action &a) {
    if (a.kind == "new")
        return "new";
    std::string choices;
    for (int c : a.choices)
        choices += (choices.empty() ? "" : ".") + std::to_string(c + 1);
    std::string line =
        a.kind + "|" + a.scene + "|" + a.target + "|" + (a.target.empty() ? "" : std::to_string(a.n)) + "|" + choices;
    if (!a.item.empty() || !a.then.empty() || a.wait)
        line += "|" + a.item;
    if (!a.then.empty() || a.wait)
        line += "|" + a.then;
    if (a.wait)
        line += "|" + std::to_string(a.wait);
    return line;
}

bool fromLine(const std::string &line, Action &a) {
    const std::vector<std::string> f = split(line, '|');
    if (f.empty() || f[0].empty() || f[0][0] == '#')
        return false;
    a = Action();
    a.kind = f[0];
    if (f.size() > 1)
        a.scene = f[1];
    if (f.size() > 2)
        a.target = f[2];
    if (f.size() > 3 && !f[3].empty())
        a.n = std::atoi(f[3].c_str());
    if (f.size() > 4 && !f[4].empty())
        for (const std::string &c : split(f[4], '.'))
            a.choices.push_back(std::atoi(c.c_str()) - 1);
    if (f.size() > 5)
        a.item = f[5];
    if (f.size() > 6)
        a.then = f[6];
    if (f.size() > 7)
        a.wait = std::atoi(f[7].c_str());
    return true;
}

// The game played without a window by a player who acts, waits for the
// game to settle, and looks at the story state.
class Player {
public:
    Player(const Archive &files, const GameInfo *game, double limit, System *threeD = nullptr, bool characters = false,
           bool sound = false)
        : _limit(limit) {
        _sys.threeD = threeD;
        _sys.characters = characters;
        _screen.create(game ? game->width : kScreenW, game ? game->height : kScreenH, PixelFormat::kRGBA32);
        // With sound, a mixer the game's clock drives (no device): voices
        // and waited-for sounds take their own time, and lines play out.
        if (sound)
            _mixer = std::make_unique<audio::Mixer>(kMixRate);
        // The fonts, for -shot's boxes and captions.
        const bool haveFonts = !_fonts.load(files, game ? game->fonts : std::vector<GameFont>());
        _ctx =
            std::make_unique<ViewerContext>(ViewerContext{_sys,
                                                          files,
                                                          _mixer.get(),
                                                          _screen,
                                                          std::filesystem::temp_directory_path() / "reluva-awe-solve",
                                                          haveFonts ? &_fonts : nullptr,
                                                          {},
                                                          -1,
                                                          game});
        // As reluva runs it: without the scene browser, its overlays or keys.
        _page = std::make_unique<ScenePage>(*_ctx);
        _page->cutLines = !sound;
        _page->onLog = [this](const std::string &l) {
            _log.push_back(l);
            if (l.find("movie credits") != std::string::npos)
                _credits = true;
            // A script's own "unlock" (till its "lock"): clicks taken in
            // between are a player's way in.
            const size_t at = l.find_first_not_of(' ');
            if (at != std::string::npos && (l.compare(at, std::string::npos, "unlock") == 0))
                _unlocked = true;
            else if (at != std::string::npos && l.compare(at, std::string::npos, "lock") == 0)
                _unlocked = false;
            // A line said ("    speaker: text"): -shot <n>l<k> takes the k-th
            // of action n a second after it starts.
            if (at == 4 && l.find(": ") != std::string::npos && l.find(' ', at) > l.find(':', at)) {
                linesSaid++;
                if (const auto s = lineShots.find({action, linesSaid}); s != lineShots.end())
                    lineShotAt = _sys.now + 1000, lineShotFile = s->second;
            }
        };
        _page->setDrawing(false);
        _page->activate();
        // The timer stopped but for "wait": the same route the same by the
        // mouse, by the hand and with sound, whatever time its lines take.
        _page->clockRuns = false;
        _page->chooser = [this](const std::vector<std::string> &choices) { return choose(choices); };
        _page->watchConditions([this](std::string_view clause, bool holds) {
            if (_watching)
                tested.emplace(std::string(clause), holds);
        });
    }

    ScenePage &page() { return *_page; }
    // The game's clock, in milliseconds since it started.
    uint64_t gameMs() const { return _sys.now; }

    // -shot <n>c<k>: before the k-th choice of action n is taken, a shot
    // of the box.
    // -shot <n>l<k>: a second into a line
    std::map<std::pair<size_t, size_t>, std::string> choiceShots;
    std::map<std::pair<size_t, size_t>, std::string> lineShots;
    size_t linesSaid = 0;
    uint64_t lineShotAt = 0;
    std::string lineShotFile;
    size_t action = 0;    // the playthrough's action being done, from 1
    bool drawing = false; // -draw: every frame drawn, as in a window (RELUVA_PERF times them)

    // -shot: the screen as it is now, drawn (the 3D under the 2D with a
    // window), saved to `file` as a TGA.
    bool shot(const std::filesystem::path &file) {
        _page->setDrawing(true);
        _page->requestScreenshot(file);
        std::error_code ec;
        std::filesystem::remove(file, ec);
        for (int i = 0; i < 10 && !std::filesystem::exists(file); i++)
            step();
        _page->setDrawing(drawing);
        return std::filesystem::exists(file);
    }

    // The game saved to memory as the save screen saves it, with the scene
    // left last (which a saved game doesn't keep, and "lastscene" tests)
    // after it; and loaded again.
    std::vector<uint8_t> snapshot() const {
        std::vector<uint8_t> out = _page->saveToMemory();
        const std::string &last = _page->gameState().lastScene;
        out.insert(out.end(), last.begin(), last.end());
        out.push_back(uint8_t(last.size()));
        return out;
    }
    bool restore(const std::vector<uint8_t> &data) {
        if (data.empty())
            return false;
        const size_t n = data.back();
        if (n + 1 > data.size())
            return false;
        const std::vector<uint8_t> save(data.begin(), data.end() - long(n + 1));
        if (!_page->loadFromMemory(save))
            return false;
        const bool ok = settle();
        _page->setLastScene(std::string(data.end() - long(n + 1), data.end() - 1));
        return ok;
    }
    std::vector<std::string> &log() { return _log; }
    bool credits() const { return _credits; }
    /** How many of the act's completion clauses hold now. */
    int goalsMet() {
        const ActRow *row = _page->actRow();
        if (!row)
            return 0;
        int n = 0;
        for (const std::string *cell : {&row->completion, &row->completion2, &row->completion3})
            for (std::string clause : split(*cell, ',')) {
                while (!clause.empty() && clause.front() == ' ')
                    clause.erase(0, 1);
                while (!clause.empty() && clause.back() == ' ')
                    clause.pop_back();
                if (!clause.empty() && clause != "0" && _page->holds(clause))
                    n++;
            }
        return n;
    }
    std::string problem;      // why the last action failed, if it did
    std::set<int> timerWaits; // the waits the timer's conditions so far ask for, in seconds
    // What could be clicked while the last action's scripts ran
    // ("scene|name#n").
    std::set<std::string> inBetween;
    // The clauses of conditions the last action had tested, and what each
    // was the first time.
    std::map<std::string, bool> tested;
    // The scenes conditions have asked whether they were visited in the
    // act ("beenthere ext.tennis_court01"): their visits are story to the
    // search, as tags are (George comes to the beach once Poirot has
    // been to the tennis court).
    std::set<std::string> visitsAsked;

    // Runs the game till it settles: nothing running, nothing said, for 3
    // s. False if it sticks (an event that doesn't end) or runs past the
    // limit.
    bool settle() {
        const uint64_t start = _sys.now;
        uint64_t quietSince = 0;
        uint64_t eventSince = _sys.now;
        std::string lastEvent;
        size_t lastLog = _log.size();
        while (_sys.now - start < uint64_t(_limit * 1000)) {
            step();
            if (!lineShotFile.empty() && _sys.now >= lineShotAt) {
                const std::string file = std::exchange(lineShotFile, std::string());
                std::printf("  shot at line %zul%zu: %s %s\n", action, linesSaid, file.c_str(),
                            shot(file) ? "saved" : "not saved");
            }
            if (hand)
                deliver(_page->handWhileRunning());
            else
                _page->autoplay();
            const ScenePage::GameStatus st = _page->status();
            if (st.idle)
                _unlocked = false;
            if (!st.idle && _unlocked && _page->clickable()) {
                // Clicks are taken while this runs, after its "unlock" (a
                // walk's or a turn's clicks are the same as clicks once
                // it's done): what could be clicked is noted, and the
                // click waited for made.
                const std::vector<std::string> names = _page->clickables();
                std::map<std::string, int> seen;
                for (size_t i = 0; i < names.size(); i++) {
                    const std::string id = names[i] + "#" + std::to_string(seen[names[i]]++);
                    if (id == _then) {
                        _then.clear();
                        int x;
                        int y;
                        if (hand && _page->pointFor(i, x, y))
                            deliver({ScenePage::HandInput::Kind::kClick, x, y, 0});
                        else
                            _page->click(i);
                        break;
                    }
                    inBetween.insert(st.scene + "|" + id);
                }
            }
            // (An event that goes on doing things, a conversation's lines
            // played out, isn't stuck.)
            if (st.event != lastEvent || st.idle || _log.size() != lastLog)
                lastEvent = st.event, eventSince = _sys.now, lastLog = _log.size();
            if (!st.idle && _sys.now - eventSince > 120000) {
                problem = "stuck: " + st.event + " (in " + st.scene + ")";
                return false;
            }
            const bool quiet = st.idle && !st.talking && !st.movie && !st.loading && !st.fading;
            if (!quiet)
                quietSince = 0;
            else if (!quietSince)
                quietSince = _sys.now;
            else if (_sys.now - quietSince > 3000)
                return true;
        }
        problem = "still going after " + std::to_string(int(_limit)) + " s";
        return false;
    }

    // What a player could do now, each with no choices yet.
    std::vector<Action> actions() {
        std::vector<Action> out;
        ScenePage &p = *_page;
        const std::string scene = p.status().scene;
        if (p.inMenu())
            return out;
        if (!p.puzzleOpen().empty() && !p.puzzleSolved()) {
            Action a;
            a.kind = "solve";
            a.scene = scene;
            a.target = p.puzzleOpen();
            out.push_back(a);
        }
        const std::vector<std::string> names = p.clickables();
        std::map<std::string, int> seen;
        for (size_t i = 0; i < names.size(); i++) {
            Action a;
            a.scene = scene;
            a.target = names[i];
            a.n = seen[names[i]]++;
            a.kind = "click";
            // With -mouse, only what the game's pick finds somewhere (an
            // act's door over its base's hides the base's), with the item
            // in hand for a use (Antoinette in the forest, by her bones).
            int x;
            int y;
            if (p.clickRuns(i) && (!mouse || p.pointFor(i, x, y, std::string())))
                out.push_back(a);
            // (The items the cursor shows it would take: the others are
            // only Antoinette's "can't".)
            for (const std::string &item : p.usableItems(i)) {
                if (mouse && !p.pointFor(i, x, y, item))
                    continue;
                Action u = a;
                u.kind = "use";
                u.item = item;
                out.push_back(u);
            }
        }
        for (const std::vector<std::string> &parts : p.combinations()) {
            Action a;
            a.kind = "combine";
            a.scene = scene;
            for (const std::string &part : parts)
                a.item += (a.item.empty() ? "" : "+") + part;
            out.push_back(a);
        }
        for (const std::string &item : p.decombinable()) {
            Action a;
            a.kind = "decombine";
            a.scene = scene;
            a.item = item;
            out.push_back(a);
        }
        for (const std::string &item : p.flippableItems()) {
            Action a;
            a.kind = "flip";
            a.scene = scene;
            a.item = item;
            out.push_back(a);
        }
        for (const std::string &doc : p.readableDocuments()) {
            Action a;
            a.kind = "read";
            a.scene = scene;
            a.item = doc;
            out.push_back(a);
        }
        for (const std::vector<std::string> &items : p.examinable()) {
            Action a;
            a.kind = "examine";
            a.scene = scene;
            for (const std::string &item : items)
                a.item += (a.item.empty() ? "" : "+") + item;
            out.push_back(a);
        }
        // Time let pass, as long as the timer's conditions so far ask.
        for (const int s : timerWaits) {
            if (p.gameState().clock >= float(s))
                continue; // waited that long already
            Action a;
            a.kind = "wait";
            a.scene = scene;
            a.target = std::to_string(s);
            out.push_back(a);
        }
        for (const auto &[person, thing] : p.matchingPrints()) {
            Action a;
            a.kind = "compare";
            a.scene = scene;
            a.item = person + "+" + thing;
            out.push_back(a);
        }
        for (int car : p.travelCars()) {
            Action a;
            a.kind = "travel";
            a.scene = scene;
            a.target = std::to_string(car);
            out.push_back(a);
        }
        return out;
    }

    // Does the action, then lets the game settle. Its choices are taken
    // as given, then the least taken; what was taken is written back.
    bool act(Action &a) {
        problem.clear();
        _forced = a.choices;
        _then = a.then;
        inBetween.clear();
        tested.clear();
        _watching = true;
        _taken.clear();
        _offered.clear();
        _counts.clear();
        ScenePage &p = *_page;
        bool ok = true;
        if (a.wait)
            p.passTime(float(a.wait));
        if (a.kind == "new") {
            p.startAt("new");
            _credits = false;
        } else if (a.kind == "start") {
            p.startAt(a.target);
            _credits = false;
        } else if (hand && handDoes(a, ok)) {
            // Done by the mouse and keys alone (ok: whether it could be).
        } else if (a.kind == "click" || a.kind == "use") {
            const std::vector<std::string> names = p.clickables();
            int index = -1;
            for (int i = 0, k = 0; i < int(names.size()); i++)
                if (names[size_t(i)] == a.target && k++ == a.n) {
                    index = i;
                    break;
                }
            int x = 0;
            int y = 0;
            if (index < 0) {
                ok = false, problem = "no " + a.target + " to click in " + p.status().scene;
            } else if (mouse && p.pointFor(size_t(index), x, y, a.kind == "use" ? a.item : std::string())) {
                // As a player's mouse: the item taken up, the mouse moved
                // there and clicked; the game's pick finds what it does.
                if (a.kind == "use")
                    p.takeUp(a.item);
                Event ev;
                ev.mouseX = x, ev.mouseY = y;
                ev.type = EventType::kMouseMove;
                p.handleEvent(ev);
                ev.type = EventType::kMouseDown, ev.button = MouseButton::kLeft, ev.clicks = 1;
                p.handleEvent(ev);
                ev.type = EventType::kMouseUp;
                p.handleEvent(ev);
                clicked++;
                points.push_back(toLine(a) + " at " + std::to_string(x) + "," + std::to_string(y));
            } else {
                if (mouse)
                    missed.push_back(toLine(a) + " (" + p.status().scene + ")");
                if (a.kind == "click")
                    ok = p.click(size_t(index));
                else
                    p.useOn(a.item, size_t(index));
            }
        } else if (a.kind == "combine") {
            ok = p.combineItems(split(a.item, '+'));
            if (!ok)
                problem = "can't combine " + a.item;
        } else if (a.kind == "decombine") {
            ok = p.decombineItem(a.item);
            if (!ok)
                problem = "can't take " + a.item + " apart";
        } else if (a.kind == "flip") {
            ok = p.flipItem(a.item);
            if (!ok)
                problem = "can't look at the back of " + a.item;
        } else if (a.kind == "read") {
            ok = p.readDocument(a.item);
            if (!ok)
                problem = "can't read " + a.item;
        } else if (a.kind == "wait") {
            p.passTime(float(std::atof(a.target.c_str())));
        } else if (a.kind == "examine") {
            ok = p.examineItems(split(a.item, '+'));
            if (!ok)
                problem = "can't examine " + a.item;
        } else if (a.kind == "run") {
            // A script run as a scene's (for looking into things; not a
            // player's).
            p.runCommands(a.target);
        } else if (a.kind == "solve") {
            // The puzzle's inputs, each with the game run on till its
            // scripts are done.
            ok = p.puzzleOpen() == a.target;
            for (int n = 0; ok && n < 1000 && !p.puzzleSolved(); n++) {
                if (p.puzzleOpen() != a.target)
                    break; // solved and left (attwn's deposit boxes)
                if (!p.puzzleStep()) {
                    ok = false;
                    break;
                }
                for (int k = 0; k < 2 || (!p.status().idle && k < 3000); k++) {
                    step();
                    p.autoplay();
                }
            }
            if (!ok)
                problem = "can't solve the " + a.target;
        } else if (a.kind == "compare") {
            const std::vector<std::string> cards = split(a.item, '+');
            ok = cards.size() == 2 && p.comparePrintCards(cards[0], cards[1]);
            if (!ok)
                problem = "can't compare " + a.item;
        } else if (a.kind == "travel") {
            ok = p.travel(std::atoi(a.target.c_str()));
            if (!ok)
                problem = "can't travel to car (or slot) " + a.target;
        } else {
            ok = false, problem = "unknown action " + a.kind;
        }
        if (ok)
            ok = settle();
        _watching = false;
        // The timer's conditions tested: a wait as long as each asks.
        for (const auto &[clause, held] : tested) {
            const size_t at = clause.find("timer ");
            if (at == std::string::npos)
                continue;
            const std::string n = clause.substr(at + 6);
            if (!n.empty() && (n[0] == '<' || n[0] == '>'))
                timerWaits.insert(std::atoi(n.c_str() + 1) + 1);
        }
        if (ok && !_then.empty())
            ok = false, problem = _then + " couldn't be clicked while it ran";
        a.choices = _taken;
        a.offered = _offered;
        return ok;
    }

    // The story state as words: what the search tells states apart by
    // (the scene, act, tags, items and conversations) and, separately, the
    // scenes seen (beenhere).
    std::set<std::string> features(bool withSeen) const {
        std::set<std::string> out;
        const GameState &s = _page->gameState();
        out.insert("act " + s.act);
        out.insert("scene " + s.scene);
        // And Then There Were None's timer, stopped in the tools but for
        // "wait" (its whole seconds).
        if (s.game && s.game->clock)
            out.insert("timer " + std::to_string(int(s.clock)));
        out.insert("last " + s.lastScene); // "lastscene" is tested (where the shoes are compared)
        for (const auto &[name, v] : s.tags)
            out.insert("tag " + name + " " + std::to_string(v));
        // Each item and state (just taken or in hand: in the bag), and
        // whether there's more than one: a second shows, but a third is no
        // new state (a puzzle solved again after a load gives its item again,
        // as the game's does, and the search would go on taking them).
        std::map<std::string, int> items;
        for (const GameState::Item &i : s.items)
            items[i.name + " " + std::to_string(i.state == 1 || i.state == 3 ? 2 : i.state)]++;
        for (const auto &[item, n] : items)
            out.insert("item " + item + (n > 1 ? " x2+" : ""));
        for (const auto &[key, t] : s.talks)
            out.insert("talk " + key + " " + std::to_string(t.status) + " " + std::to_string(t.nest));
        for (const std::string &scene : visitsAsked)
            if (_page->holds("beenthere " + scene))
                out.insert("been " + scene);
        for (const auto &[name, v] : s.texts)
            if (name.rfind("savedscene", 0) != 0 && withSeen)
                out.insert("seen " + name);
        return out;
    }

private:
    int choose(const std::vector<std::string> &choices) {
        int pick = -1;
        const size_t at = _taken.size();
        if (const auto s = choiceShots.find({action, at + 1}); s != choiceShots.end())
            std::printf("  shot at choice %zu: %s %s\n", at + 1, s->second.c_str(),
                        shot(s->second) ? "saved" : "not saved");
        if (at < _forced.size() && _forced[at] >= 0 && _forced[at] < int(choices.size()))
            pick = _forced[at];
        for (int i = 0; i < int(choices.size()) && pick < 0; i++) {
            int best = 0;
            for (int j = 1; j < int(choices.size()); j++)
                if (_counts[choices[size_t(j)]] < _counts[choices[size_t(best)]])
                    best = j;
            pick = best;
        }
        if (pick < 0)
            return -1;
        _counts[choices[size_t(pick)]]++;
        // In the log, numbered for -shot c<k>.
        std::string offered;
        for (const std::string &c : choices)
            offered += (offered.empty() ? "" : " | ") + c.substr(0, 40);
        _log.push_back("  choice " + std::to_string(action) + "c" + std::to_string(at + 1) + ": " +
                       std::to_string(pick + 1) + " of [" + offered + "]");
        _taken.push_back(pick);
        _offered.push_back(int(choices.size()));
        return pick;
    }

    // -hand: every action and every choice by the mouse and keys, as a
    // player makes them (ScenePage::handStep), the inputs made through the
    // page's own event handling.
public:
    bool hand = false;
    // -times: the game's clock on every action's line, with the movies
    // skipped counted at their length, to set a route's acts and scenes
    // against recordings of the original.
    bool times = false;
    size_t handInputs = 0;
    std::vector<std::string> handMissed; // done the tools' way: no way to by the mouse

private:
    void deliver(const ScenePage::HandInput &in) {
        using K = ScenePage::HandInput::Kind;
        if (in.kind == K::kNone)
            return;
        handInputs++;
        Event ev;
        ev.mouseX = in.x, ev.mouseY = in.y;
        if (in.kind == K::kKey) {
            ev.type = EventType::kKeyDown, ev.key = in.key;
            _page->handleEvent(ev);
            ev.type = EventType::kKeyUp;
            _page->handleEvent(ev);
            return;
        }
        ev.type = EventType::kMouseMove;
        _page->handleEvent(ev);
        if (in.kind == K::kMove)
            return;
        ev.button = in.kind == K::kRightClick ? MouseButton::kRight : MouseButton::kLeft;
        ev.clicks = 1;
        ev.type = EventType::kMouseDown;
        _page->handleEvent(ev);
        ev.type = EventType::kMouseUp;
        _page->handleEvent(ev);
    }

    // An action as a goal for the hand, its inputs made a game frame
    // apart till it's done. False if it isn't one the hand does, or the
    // hand can't do it from here (then done the tools' way, and listed).
    bool handDoes(const Action &a, bool &ok) {
        ScenePage &p = *_page;
        ScenePage::HandGoal g;
        if (a.kind == "click" || a.kind == "use") {
            const std::vector<std::string> names = p.clickables();
            int index = -1;
            for (int i = 0, k = 0; i < int(names.size()); i++)
                if (names[size_t(i)] == a.target && k++ == a.n) {
                    index = i;
                    break;
                }
            if (index < 0)
                return false;
            g.kind = a.kind == "use" ? ScenePage::HandGoal::Kind::kUse : ScenePage::HandGoal::Kind::kClick;
            g.target = size_t(index);
            if (a.kind == "use")
                g.items = {a.item};
        } else if (a.kind == "travel") {
            g.kind = ScenePage::HandGoal::Kind::kTravel;
            g.car = std::atoi(a.target.c_str());
        } else if (a.kind == "combine") {
            g.kind = ScenePage::HandGoal::Kind::kCombine;
            g.items = split(a.item, '+');
        } else if (a.kind == "examine" ||
                   (a.kind == "decombine" && p.gameState().game && p.gameState().game->overlay)) {
            // (The game's own inventory takes one item apart as it puts
            // more together.)
            g.kind = a.kind == "examine" ? ScenePage::HandGoal::Kind::kExamine : ScenePage::HandGoal::Kind::kCombine;
            g.items = split(a.item, '+');
        } else if (a.kind == "flip") {
            g.kind = ScenePage::HandGoal::Kind::kFlip;
            g.items = {a.item};
        } else if (a.kind == "read") {
            g.kind = ScenePage::HandGoal::Kind::kRead;
            g.items = {a.item};
        } else if (a.kind == "compare") {
            g.kind = ScenePage::HandGoal::Kind::kCompare;
            g.items = split(a.item, '+');
        } else {
            return false;
        }
        for (int frames = 0; frames < 750 && !g.done && !g.failed; frames++) {
            deliver(p.handStep(g));
            step();
            deliver(p.handWhileRunning()); // a talk it started, say
        }
        if (g.done) {
            ok = true;
            return true;
        }
        handMissed.push_back(toLine(a) + " (" + p.status().scene + "; " + p.handState() + ")");
        return false;
    }

    // 40 ms of the game: its clock, the page, and the mixer's sounds (kept
    // for -wav).
    void step() {
        _sys.now += 40;
        _page->update(_sys.now);
        if (!_mixer)
            return;
        int16_t frames[kMixRate / 25 * 2];
        _mixer->mix(frames, kMixRate / 25);
        if (recording)
            mixed.insert(mixed.end(), frames, frames + kMixRate / 25 * 2);
    }

public:
    // -wav: everything mixed, stereo at kMixRate.
    static constexpr int kMixRate = 22050;
    bool recording = false;
    std::vector<int16_t> mixed;

private:
    std::unique_ptr<audio::Mixer> _mixer;
    double _limit;
    HeadlessSystem _sys;

public:
    // -mouse: clicks and uses done as a player's mouse does them, at a
    // point the game's pick finds the object; those with no such point
    // are done as before, and listed.
    bool mouse = false;
    size_t clicked = 0;
    std::vector<std::string> missed;
    std::vector<std::string> points; // each mouse click's point (-v)

private:
    GameFonts _fonts;
    Surface _screen;
    std::unique_ptr<ViewerContext> _ctx;
    std::unique_ptr<ScenePage> _page;
    std::vector<std::string> _log;
    bool _credits = false;
    std::vector<int> _forced;
    std::vector<int> _taken;
    std::vector<int> _offered;
    std::string _then;
    bool _watching = false;
    bool _unlocked = false;
    std::map<std::string, int> _counts;
};

std::string joinFeatures(const std::set<std::string> &f) {
    std::string out;
    for (const std::string &s : f)
        out += s + "\n";
    return out;
}

// The story tags: not the dialogue's "met them here" ones ("<scene>
// <conversation>", a space in the name), which change whenever a scene is
// left after a talk.
bool storyTag(const std::string &feature) {
    return feature.rfind("tag ", 0) == 0 && std::count(feature.begin(), feature.end(), ' ') == 2;
}

// How far on a state is: the story tags and items it has, then the
// conversations heard.
int progressOf(const std::set<std::string> &f) {
    int n = 0;
    for (const std::string &s : f)
        if (storyTag(s) || s.rfind("item ", 0) == 0)
            n += 2;
        else if (s.rfind("talk ", 0) == 0 && s.find(" 1 ", 5) != std::string::npos)
            n += 1;
    return n;
}

int actRank(const std::string &act) {
    int major = 0;
    int minor = 0;
    return parseActName(act, major, minor) ? major * 10 + minor : 0;
}

bool readPlaythrough(const std::string &file, std::vector<Action> &out) {
    std::ifstream in(file);
    if (!in)
        return false;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        Action a;
        if (fromLine(line, a))
            out.push_back(a);
    }
    return true;
}

void writePlaythrough(const std::string &file, const std::vector<Action> &path) {
    std::ofstream out(file);
    for (const Action &a : path)
        out << toLine(a) << "\n";
}

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): counted over a whole playthrough, across actions
size_t g_reloadDiffs = 0;

// -reloadeach: after an action the game is saved and loaded again, as the
// save and load screens do, to be played on from the loaded game; what
// the loaded game lacks or has more of is listed.
void reloadAndCompare(Player &player, size_t n, const Action &a) {
    const std::set<std::string> before = player.features(true);
    const std::vector<uint8_t> save = player.snapshot();
    if (!player.restore(save)) {
        std::printf("  after %zu (%s): couldn't load the save\n", n, toLine(a).c_str());
        g_reloadDiffs++;
        return;
    }
    const std::set<std::string> after = player.features(true);
    for (const std::string &f : before)
        if (!after.count(f))
            std::printf("  after %zu (%s): lost on loading: %s\n", n, toLine(a).substr(0, 60).c_str(), f.c_str()),
                g_reloadDiffs++;
    for (const std::string &f : after)
        if (!before.count(f))
            std::printf("  after %zu (%s): new on loading: %s\n", n, toLine(a).substr(0, 60).c_str(), f.c_str()),
                g_reloadDiffs++;
}

// -wander every n seed: from every n-th action of the route, a player who
// strays: up to `steps` actions picked at random among what can be done
// (and now and then an item used where it isn't wanted), the game saved
// and loaded again at random points; then the route goes on from where it
// was left. What goes wrong is listed: an action that sticks or fails, a
// load that loses something, a script verb not done, a scene with nothing
// to do and no way on.
struct Wander {
    size_t every = 0;
    size_t steps = 30;
    std::mt19937 rng{1};
    size_t walks = 0;
    size_t actions = 0;
    size_t problems = 0;
    std::set<std::string> scenes;
};

void wander(Player &player, size_t at, Wander &w) {
    const std::vector<uint8_t> back = player.snapshot();
    w.walks++;
    auto problem = [&](const std::string &what) {
        w.problems++;
        std::printf("  wander from %zu: %s\n", at, what.c_str());
    };
    std::string trail;
    for (size_t k = 0; k < w.steps; k++) {
        std::vector<Action> can = player.actions();
        const ScenePage::GameStatus st = player.page().status();
        if (player.page().inMenu() || player.credits())
            break;
        w.scenes.insert(st.scene);
        if (can.empty()) {
            problem("nothing to do in " + st.scene + " (after" + trail + ")");
            break;
        }
        Action a;
        // One in eight: an item from the bag used on anything clickable
        // (mostly "that won't work").
        const std::vector<std::string> names = player.page().clickables();
        std::vector<std::string> bag;
        for (const GameState::Item &i : player.page().gameState().items)
            if (i.state == 1 || i.state == 2)
                bag.push_back(i.name);
        if (!names.empty() && !bag.empty() && w.rng() % 8 == 0) {
            const size_t t = w.rng() % names.size();
            a.kind = "use";
            a.scene = st.scene;
            a.target = names[t];
            a.n = int(std::count(names.begin(), names.begin() + long(t), names[t]));
            a.item = bag[w.rng() % bag.size()];
        } else {
            a = can[w.rng() % can.size()];
        }
        const size_t logAt = player.log().size();
        const bool ok = player.act(a);
        w.actions++;
        trail += " " + toLine(a).substr(0, 70) + ";";
        for (size_t i = logAt; i < player.log().size(); i++)
            if (player.log()[i].find("not done yet") != std::string::npos ||
                player.log()[i].find("(no scene") != std::string::npos)
                problem(player.log()[i] + " (" + toLine(a) + ")");
        if (!ok) {
            problem(toLine(a) + ": " + player.problem);
            break;
        }
        if (w.rng() % 6 == 0) {
            // Saved and loaded: nothing of the story lost.
            const std::set<std::string> before = player.features(true);
            const std::vector<uint8_t> save = player.snapshot();
            if (!player.restore(save)) {
                problem("couldn't load a save in " + st.scene);
                break;
            }
            const std::set<std::string> after = player.features(true);
            for (const std::string &f : before)
                if (!after.count(f))
                    problem("lost on loading: " + f);
            for (const std::string &f : after)
                if (!before.count(f))
                    problem("new on loading: " + f);
        }
    }
    if (!player.restore(back))
        problem("couldn't go back to the route");
}

// Plays a playthrough from its start; false if an action can't be done
// or the game sticks. `print` shows where each action leaves the game;
// with `reloadEach`, every action out of the menus is followed by
// reloadAndCompare().
bool replay(Player &player, std::vector<Action> &path, bool print, size_t &done, size_t logFrom = SIZE_MAX,
            const std::map<size_t, std::string> &shots = {}, const std::string &shotsDir = {}, bool reloadEach = false,
            Wander *w = nullptr) {
    done = 0;
    for (Action &a : path) {
        if (!shotsDir.empty()) {
            // -shots: the screen before every action, named by its number
            // and scene.
            char name[32];
            std::snprintf(name, sizeof name, "%04zu_", done + 1);
            if (!player.shot(shotsDir + "/" + name + player.page().status().scene + ".tga"))
                std::printf("  no shot before %zu\n", done + 1);
        }
        if (const auto s = shots.find(done + 1); s != shots.end())
            std::printf("  shot before %zu: %s %s\n", done + 1, s->second.c_str(),
                        player.shot(s->second) ? "saved" : "not saved");
        const size_t logAt = player.log().size();
        player.action = done + 1;
        player.linesSaid = 0;
        const bool ok = player.act(a);
        const ScenePage::GameStatus st = player.page().status();
        if (print && player.times)
            std::printf("%4zu %8.1f %-60s -> act %s, %s\n", done + 1,
                        double(player.gameMs()) / 1000.0 + player.page().skippedMovieSeconds(),
                        toLine(a).substr(0, 60).c_str(), st.act.c_str(), st.scene.c_str());
        else if (print)
            std::printf("%4zu %-60s -> act %s, %s\n", done + 1, toLine(a).substr(0, 60).c_str(), st.act.c_str(),
                        st.scene.c_str());
        if (done + 1 >= logFrom)
            for (size_t i = logAt; i < player.log().size(); i++)
                std::printf("      %s\n", player.log()[i].c_str());
        if (!ok) {
            std::printf("  failed: %s\n", player.problem.c_str());
            return false;
        }
        done++;
        if (reloadEach && !player.page().inMenu())
            reloadAndCompare(player, done, a);
        if (w && w->every && done % w->every == 0 && !player.page().inMenu())
            wander(player, done, *w);
    }
    return true;
}

struct Node {
    std::vector<uint8_t> save;
    size_t path = 0; // into the search's paths: the actions that led here
    int progress = 0;
    int depth = 0;
    int tier = 0;         // 1: nothing in it is new to its scene (no novelty)
    bool promise = false; // an item can be used there (the cursor would show it)
    std::string key;
};

} // namespace

int aweCommandSolve(int argc, char **argv) {
    g_reloadDiffs = 0; // (awe game-check runs several in one process)
    // reluva-tool awe game-run <game> -solve <out> [-from <file>] [-budget n] [-level n] [-noclimb]
    //     [-goal text] [-t s] [-v]
    // reluva-tool awe game-run <game> -play <file> [-list] [-reload] [-log n] [-mouse]
    //     [-3d [-draw] | -characters] [-sound] [-wav file] [-times] [-shot n|<n>c<k> out.tga]... [-shots dir]
    //     [-savegame <file.ac3> <name>] [-v]

    // As the game opens them (attwn's renamed and scrambled ones).
    std::unique_ptr<reluva::Archive> archive;
    const GameInfo *game = nullptr;
    if (reluva::Error e = reluva::awe::openInstall(argv[2], archive, &game)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const reluva::Archive &files = *archive;
    std::string solveTo;
    std::string playFile;
    std::string fromFile;
    std::string goal;
    int budget = 1000000;
    int levelBudget = 5000;
    bool climb = true;
    // Seconds of game time one action may take: Evil Under the Sun's
    // last click in act 7 runs the act 8 summation, about 18 minutes with
    // sound, as in a longplay of the original.
    double limit = 1800;
    bool reloadEach = false;
    Wander wanderer;
    bool verbose = false;
    bool list = false;
    bool reload = false;
    bool mouse = false;
    bool hand = false;
    bool times = false;
    bool threeD = false;
    bool characters = false;
    bool draw = false;
    bool sound = false;
    std::string wavFile;
    std::string saveTo;
    std::string saveName;
    std::map<size_t, std::string> shots;
    std::string shotsDir; // -shots: a frame before every action
    std::map<std::pair<size_t, size_t>, std::string> choiceShots;
    std::map<std::pair<size_t, size_t>, std::string> lineShots; // -shot: before which action or choice, to which file
    size_t logFrom = SIZE_MAX;                                  // -log n: the script log from the n-th action on
    for (int i = 3; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "-solve" && i + 1 < argc)
            solveTo = argv[++i];
        else if (a == "-play" && i + 1 < argc)
            playFile = argv[++i];
        else if (a == "-from" && i + 1 < argc)
            fromFile = argv[++i];
        else if (a == "-goal" && i + 1 < argc)
            goal = argv[++i];
        else if (a == "-budget" && i + 1 < argc)
            budget = std::atoi(argv[++i]);
        else if (a == "-level" && i + 1 < argc)
            levelBudget = std::atoi(argv[++i]);
        else if (a == "-noclimb")
            climb = false;
        else if (a == "-t" && i + 1 < argc)
            limit = std::atof(argv[++i]);
        else if (a == "-v")
            verbose = true;
        else if (a == "-log" && i + 1 < argc)
            logFrom = size_t(std::atoi(argv[++i]));
        else if (a == "-list")
            list = true;
        else if (a == "-times")
            times = true;
        else if (a == "-reload")
            reload = true;
        else if (a == "-savegame" && i + 2 < argc)
            // Without the characters a save has no player record, and
            // ac.exe loading one loses the player at its next walk.
            saveTo = argv[i + 1], saveName = argv[i + 2], characters = true, i += 2;
        else if (a == "-reloadeach")
            reloadEach = true;
        else if (a == "-wander" && i + 2 < argc)
            wanderer.every = size_t(std::atoi(argv[i + 1])), wanderer.rng.seed(unsigned(std::atoi(argv[i + 2]))),
            i += 2;
        else if (a == "-wandersteps" && i + 1 < argc)
            wanderer.steps = size_t(std::atoi(argv[++i]));
        else if (a == "-mouse")
            mouse = true;
        else if (a == "-hand")
            mouse = hand = true;
        else if (a == "-3d")
            threeD = true;
        else if (a == "-draw")
            draw = true;
        else if (a == "-characters")
            characters = true;
        else if (a == "-sound")
            sound = true;
        else if (a == "-wav" && i + 1 < argc)
            sound = true, wavFile = argv[++i];
        else if (a == "-shots" && i + 1 < argc)
            shotsDir = argv[++i];
        else if (a == "-shot" && i + 2 < argc && std::strchr(argv[i + 1], 'l'))
            lineShots[{size_t(std::atoi(argv[i + 1])), size_t(std::atoi(std::strchr(argv[i + 1], 'l') + 1))}] =
                argv[i + 2],
                                                                                                        i += 2;
        else if (a == "-shot" && i + 2 < argc && std::strchr(argv[i + 1], 'c'))
            choiceShots[{size_t(std::atoi(argv[i + 1])), size_t(std::atoi(std::strchr(argv[i + 1], 'c') + 1))}] =
                argv[i + 2],
                                                                                                          i += 2;
        else if (a == "-shot" && i + 2 < argc)
            shots[size_t(std::atoi(argv[i + 1]))] = argv[i + 2], i += 2;
    }
    // -3d: a window's renderer (under a display, real or virtual), so the
    // characters load and are picked by their bones.
    std::unique_ptr<SdlSystem> window;
    if (threeD) {
        window = std::make_unique<SdlSystem>();
        if (Error e = window->init()) {
            std::fprintf(stderr, "-3d: %s\n", e.message.c_str());
            return 1;
        }
    }
    // -characters: the characters loaded without a window (drawn
    // nowhere), so their routines run and the pick finds them.
    // -sound: the voices and sounds played, by a mixer the game's clock
    // drives, and lines left to play out; -wav <file> keeps what's mixed.
    Player player(files, game, limit, window.get(), characters, sound);
    player.recording = !wavFile.empty();
    player.mouse = mouse;
    if ((player.drawing = draw))
        player.page().setDrawing(true);
    player.hand = hand;
    player.times = times;
    player.choiceShots = choiceShots;
    player.lineShots = lineShots;

    if (!playFile.empty()) {
        std::vector<Action> path;
        if (!readPlaythrough(playFile, path)) {
            std::fprintf(stderr, "can't read %s\n", playFile.c_str());
            return 1;
        }
        size_t done = 0;
        const bool ok = replay(player, path, true, done, logFrom, shots, shotsDir, reloadEach,
                               wanderer.every ? &wanderer : nullptr);
        if (wanderer.every)
            std::printf("wandered %zu times off the route, %zu actions in %zu scenes: %zu problems\n", wanderer.walks,
                        wanderer.actions, wanderer.scenes.size(), wanderer.problems);
        if (reloadEach)
            std::printf("saved and loaded after every action: %zu differences\n", g_reloadDiffs);
        if (!saveTo.empty()) {
            // Where the route stopped, as the save screen would save it,
            // for the game itself to load.
            const std::vector<uint8_t> save = player.page().saveToMemory(saveName);
            std::ofstream(saveTo, std::ios::binary)
                .write(reinterpret_cast<const char *>(save.data()), std::streamsize(save.size()));
        }
        if (!wavFile.empty()) {
            // 16-bit stereo PCM.
            std::ofstream out(wavFile, std::ios::binary);
            auto u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char *>(&v), 4); };
            auto u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char *>(&v), 2); };
            const uint32_t bytes = uint32_t(player.mixed.size() * 2);
            out.write("RIFF", 4), u32(36 + bytes), out.write("WAVEfmt ", 8), u32(16), u16(1), u16(2);
            u32(Player::kMixRate), u32(Player::kMixRate * 4), u16(4), u16(16), out.write("data", 4), u32(bytes);
            out.write(reinterpret_cast<const char *>(player.mixed.data()), std::streamsize(bytes));
        }
        const ScenePage::GameStatus st = player.page().status();
        std::printf("%zu of %zu actions; act %s, scene %s; %s; %.1f minutes of game time\n", done, path.size(),
                    st.act.c_str(), st.scene.c_str(), player.credits() ? "the credits were reached" : "no credits",
                    player.gameMs() / 60000.0);
        if (hand) {
            std::printf("%zu inputs by the hand; %zu actions it couldn't do:\n", player.handInputs,
                        player.handMissed.size());
            for (const std::string &m : player.handMissed)
                std::printf("  %s\n", m.c_str());
        }
        if (mouse) {
            std::printf("%zu clicks and uses by the mouse; %zu with no point the game's pick finds them at:\n",
                        player.clicked, player.missed.size());
            for (const std::string &m : player.missed)
                std::printf("  %s\n", m.c_str());
            if (verbose)
                for (const std::string &m : player.points)
                    std::printf("  clicked %s\n", m.c_str());
        }
        if (verbose)
            for (const std::string &l : player.log())
                std::printf("%s\n", l.c_str());
        if (reload) {
            // Saved and loaded again, as the search does.
            const std::set<std::string> before = player.features(true);
            const std::vector<uint8_t> save = player.snapshot();
            const size_t from = player.log().size();
            player.restore(save);
            const std::set<std::string> after = player.features(true);
            for (const std::string &f : before)
                if (!after.count(f))
                    std::printf("  lost on loading: %s\n", f.c_str());
            for (const std::string &f : after)
                if (!before.count(f))
                    std::printf("  new on loading: %s\n", f.c_str());
            if (verbose)
                for (size_t i = from; i < player.log().size(); i++)
                    std::printf("%s\n", player.log()[i].c_str());
        }
        if (list) {
            // What could be done next, and the story state.
            for (const Action &a : player.actions())
                std::printf("  can: %s\n", toLine(a).c_str());
            for (const std::string &f : player.features(true))
                std::printf("  %s\n", f.c_str());
        }
        // Passed: the credits reached, and nothing listed by -reloadeach,
        // -wander or -hand.
        return ok && player.credits() && g_reloadDiffs == 0 && wanderer.problems == 0 && player.handMissed.empty() ? 0
                                                                                                                   : 1;
    }

    // The search. Its start: the playthrough given, else a new game and Play.
    std::vector<Action> start;
    if (!fromFile.empty() && !readPlaythrough(fromFile, start)) {
        std::fprintf(stderr, "can't read %s\n", fromFile.c_str());
        return 1;
    }
    size_t done = 0;
    if (start.empty()) {
        // A new game, then the main menu's New Game.
        Action n;
        n.kind = "new";
        std::vector<Action> menu{n};
        if (!replay(player, menu, verbose, done)) {
            std::printf("a new game doesn't start\n");
            return 1;
        }
        Action play;
        play.kind = "click";
        play.scene = player.page().status().scene;
        play.target = game ? game->flow.newGame : GameFlow().newGame;
        start = {n, play};
        menu = {play};
        if (!replay(player, menu, verbose, done)) {
            std::printf("the start doesn't play (%s)\n", play.target.c_str());
            return 1;
        }
    } else if (!replay(player, start, verbose, done)) {
        std::printf("the start doesn't play (%zu of %zu)\n", done, start.size());
        return 1;
    }
    // Every path found, by index; each a parent's and one action more.
    struct Step {
        size_t parent; // SIZE_MAX: the start
        Action action;
    };
    std::vector<Step> steps;
    auto pathOf = [&](size_t i) {
        std::vector<Action> out;
        for (; i != SIZE_MAX; i = steps[i].parent)
            out.push_back(steps[i].action);
        std::reverse(out.begin(), out.end());
        return out;
    };
    std::vector<Action> committed = start; // up to the root
    auto rootNode = [&]() {
        Node n;
        n.save = player.snapshot();
        n.path = SIZE_MAX;
        const std::set<std::string> f = player.features(false);
        n.key = joinFeatures(f);
        n.progress = progressOf(f);
        return n;
    };
    // States with something new to their scene first, then those where an
    // item can be used, then the furthest on, then the nearest the start.
    auto cmp = [](const Node &a, const Node &b) {
        if (a.tier != b.tier)
            return a.tier > b.tier;
        if (a.promise != b.promise)
            return b.promise;
        return a.progress != b.progress ? a.progress < b.progress : a.depth > b.depth;
    };
    std::priority_queue<Node, std::vector<Node>, decltype(cmp)> frontier(cmp);
    std::set<std::string> seenKeys;
    std::set<std::string> seenFeatures;
    std::set<std::string> triedOnce;
    std::set<std::string> seenHere;
    std::map<std::string, std::map<std::string, bool>> deadRuns; // by scene and action
    Node best;
    // The climb: each state with something new to the act's story (a story
    // tag's value, an item's state, a conversation's progress never had
    // before in the act, whichever way it was reached) becomes the root,
    // the way there kept; the roots before are kept to go back to if a
    // root leads to nothing new within the level's budget. Going back, what
    // was new is new again but for the tags the dead end was climbed to for,
    // and the dead end's story (its tags and items), or any part of it,
    // isn't climbed to again from that root or below.
    struct Level {
        std::vector<Action> committed;
        std::vector<uint8_t> save;
        std::set<std::string> actStory;
        std::vector<std::string> climbedFor; // what was new at the root above
        std::set<std::string> deadStory;     // as it was at the root
        size_t deadEndsAt = 0;               // the dead ends known then
    };
    std::vector<Level> levels;
    std::set<std::string> actStory; // the story features had in the act
    std::vector<std::set<std::string>> deadEnds;
    // The story tags a dead end was climbed to for (a tube filled), not new
    // again from its root or below, whatever comes with them; from a root
    // further back they may be (one of the engine's three parts, short of
    // the budget from one place, done from another). Not its conversations,
    // items or visits, which may be the way on from somewhere else (Will's
    // return, which leads to the island).
    std::set<std::string> deadStory;
    // Tags the game has been seen to take away again (the engine's caps,
    // open and shut by a click): switches, not a reason to climb.
    std::set<std::string> switches;
    auto tagName = [](const std::string &x) { return x.substr(4, x.find(' ', 4) - 4); };
    // Nothing a dead end hadn't: the chemist's ten tubes, filled in any
    // order, are thousands of outlines, each smaller one of them as far.
    auto deadEndHas = [&](const std::set<std::string> &outline) {
        return std::any_of(deadEnds.begin(), deadEnds.end(), [&](const std::set<std::string> &d) {
            return std::includes(d.begin(), d.end(), outline.begin(), outline.end());
        });
    };
    auto storyFeature = [](const std::string &x) {
        return storyTag(x) || x.rfind("item ", 0) == 0 || x.rfind("talk ", 0) == 0 || x.rfind("been ", 0) == 0;
    };
    // The tags whose values the game compares ("tag alibis >9"), as the
    // conditions tested so far show, and the highest number each is
    // compared with: of the others only whether they're there counts as new
    // (a count of Poirot's reminders goes up for ever), and of these no
    // value past that number (a pair of shoes compared again and again
    // counts each time, the data testing one tag and setting another).
    std::map<std::string, int> valued;
    auto storyOf = [&](const std::string &x) {
        if (!storyTag(x))
            return x;
        const size_t name = x.find(' ') + 1;
        const size_t value = x.find(' ', name);
        const auto it = valued.find(x.substr(name, value - name));
        if (it == valued.end())
            return x.substr(0, value);
        return x.substr(0, value + 1) + std::to_string(std::min(std::atoi(x.c_str() + value + 1), it->second + 1));
    };
    // A dead end's story: its tags and items, and its conversations' progress
    // and visits too (the island's talks are new where its tags, the sea
    // tractor's way, were had before).
    auto storyOutline = [&](const std::set<std::string> &f) {
        std::set<std::string> out;
        for (const std::string &x : f)
            if (storyFeature(x))
                out.insert(storyOf(x));
        return out;
    };
    auto noteTested = [&](const std::map<std::string, bool> &tested) {
        for (const auto &[clause, held] : tested) {
            std::string c = clause;
            while (!c.empty() && (c[0] == '!' || c[0] == ' '))
                c.erase(0, 1);
            const std::vector<std::string> w = split(c, ' ');
            if (w.size() == 2 && (w[0] == "beenthere" || w[0] == "beenhere") && w[1] != "this")
                player.visitsAsked.insert(fs::toLower(w[1]));
            if (w.size() >= 3 && w[0] == "tag" && !w[2].empty() &&
                (std::isdigit(uint8_t(w[2][0])) || w[2][0] == '<' || w[2][0] == '>' || w[2][0] == '-')) {
                const int n = std::atoi(w[2].c_str() + (w[2][0] == '<' || w[2][0] == '>'));
                const auto it = valued.find(w[1]);
                valued[w[1]] = it == valued.end() ? n : std::max(it->second, n);
            }
        }
    };
    std::vector<uint8_t> rootSave;
    std::set<std::string> rootOutline; // the dead end's, if it comes to that
    int rootProgress = 0;
    int levelExpansions = 0;
    int rootGoals = 0;
    // A new root that meets no more of the act's completion clauses than
    // the root waits while the level looks on for one that does: Evil
    // Under the Sun's act 4 has the chemist's bench, ten tubes of story
    // the act doesn't ask for, nearer than Will's ride to the island.
    // Only where an act ends by counting its clauses: Orient Express's are
    // mostly "0", ended by scripts, and every root would wait.
    struct Candidate {
        bool set = false;
        std::vector<uint8_t> save;
        std::vector<Action> more;
        std::vector<std::string> newToAct;
        std::set<std::string> actStory; // before them
        int found = 0;
    };
    Candidate candidate;
    const int lookahead = levelBudget / 2;
    auto reset = [&]() {
        frontier = decltype(frontier)(cmp);
        seenKeys.clear();
        seenFeatures.clear();
        triedOnce.clear();
        seenHere.clear();
        deadRuns.clear();
        steps.clear();
        Node root = rootNode();
        rootSave = root.save;
        rootOutline = storyOutline(player.features(false));
        rootProgress = root.progress;
        levelExpansions = 0;
        rootGoals = player.goalsMet();
        candidate = Candidate();
        for (const std::string &x : player.features(false))
            if (storyFeature(x))
                actStory.insert(storyOf(x));
        for (const std::string &x : player.features(true))
            if (x.rfind("talk ", 0) != 0)
                seenHere.insert(player.page().status().scene + "|" + storyOf(x));
        best = root;
        seenKeys.insert(root.key);
        for (const std::string &f : player.features(true))
            seenFeatures.insert(f);
        frontier.push(root);
        writePlaythrough(solveTo, committed);
        const ScenePage::GameStatus st = player.page().status();
        std::printf("== at act %s, scene %s, %zu actions so far (progress %d, level %zu)\n", st.act.c_str(),
                    st.scene.c_str(), committed.size(), rootProgress, levels.size());
        std::fflush(stdout);
    };
    reset();
    const auto began = std::chrono::steady_clock::now();
    int expansions = 0;
    int runs = 0;
    int skipped = 0;
    int deadCount = 0;
    double restoreTime = 0;
    double actTime = 0;
    while (expansions < budget) {
        if (candidate.set && (frontier.empty() || levelExpansions - candidate.found >= lookahead)) {
            // None better within the look ahead: the first.
            levels.push_back(
                {committed, rootSave, std::move(candidate.actStory), candidate.newToAct, deadStory, deadEnds.size()});
            actStory.insert(candidate.newToAct.begin(), candidate.newToAct.end());
            committed.insert(committed.end(), candidate.more.begin(), candidate.more.end());
            player.restore(candidate.save);
            reset();
            continue;
        }
        if ((frontier.empty() || (climb && levelExpansions >= levelBudget)) && !levels.empty()) {
            // A dead end: back to the root before.
            std::printf("  (nothing further from here: back)\n");
            writePlaythrough(solveTo + ".deadend", committed);
            Level l = std::move(levels.back());
            levels.pop_back();
            deadEnds.resize(l.deadEndsAt);
            deadEnds.push_back(rootOutline);
            committed = std::move(l.committed);
            actStory = std::move(l.actStory);
            deadStory = std::move(l.deadStory);
            for (const std::string &x : l.climbedFor)
                if (storyTag(x))
                    deadStory.insert(x);
            player.restore(l.save);
            reset();
            continue;
        }
        if (frontier.empty())
            break;
        Node node = frontier.top();
        frontier.pop();
        expansions++;
        levelExpansions++;
        player.restore(node.save);
        {
            const std::string key = joinFeatures(player.features(false));
            if (key != node.key && verbose)
                std::printf("  (restored state differs from the one saved)\n");
        }
        std::vector<Action> todo = player.actions();
        // A scene with nothing to click, only the inventory: a dead end,
        // without trying every combination there first (And Then There
        // Were None's conversations cut to close-ups). (Not Orient
        // Express's: its route was searched without this.)
        const GameInfo *playing = player.page().gameState().game;
        if (playing && playing->overlay && std::none_of(todo.begin(), todo.end(), [](const Action &a) {
                return a.kind == "click" || a.kind == "use";
            }))
            todo.clear();
        const std::string fromAct = player.page().status().act;
        // The story without the scene: what the inventory's actions and
        // the bar's travel do doesn't depend on the scene they're done in
        // (but the car the bar's travel is from).
        std::string story;
        for (const std::string &f : split(node.key, '\n'))
            if (f.rfind("scene ", 0) != 0 && f.rfind("last ", 0) != 0)
                story += f + "\n";
        const std::string here = player.page().status().scene;
        const std::string car = here.substr(0, here.find_first_of("_."));
        const bool dropDownGame = player.page().gameState().game && player.page().gameState().game->dropDown;
        bool fresh = true;
        bool advanced = false;
        for (size_t k = 0; k < todo.size() && !advanced; k++) {
            Action a = todo[k];
            if (a.kind == "flip" || a.kind == "read" || a.kind == "combine" || a.kind == "decombine" ||
                a.kind == "compare" || a.kind == "travel" || a.kind == "wait") {
                std::string once = a.kind + "|" + a.target + "|" + a.item;
                for (int c : a.choices)
                    once += "." + std::to_string(c);
                if (a.kind == "travel")
                    // euts's stopwatch (slot 4) times the walk from the
                    // very scene it's clicked in.
                    once += "|" + (dropDownGame && a.target == "4" ? here : car);
                if (!triedOnce.insert(std::to_string(std::hash<std::string>()(story)) + once).second)
                    continue;
            }
            // The node's state again, after the action before.
            auto t0 = std::chrono::steady_clock::now();
            if (!fresh)
                player.restore(node.save);
            fresh = true;
            restoreTime += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            // An action that changed nothing before, where every condition it
            // had tested comes out the same now, would change nothing again.
            const std::string memoKey = here + "|" + toLine(a);
            if (const auto dead = deadRuns.find(memoKey); dead != deadRuns.end()) {
                bool same = true;
                for (const auto &[clause, held] : dead->second)
                    if (player.page().holds(clause) != held) {
                        same = false;
                        break;
                    }
                if (same) {
                    skipped++;
                    if (verbose) {
                        std::string why;
                        for (const auto &[clause, held] : dead->second)
                            why += " [" + clause + (held ? "]" : " no]");
                        std::printf("  (skipped %s:%s)\n", toLine(a).c_str(), why.c_str());
                    }
                    continue;
                }
            }
            fresh = false;
            auto t1 = std::chrono::steady_clock::now();
            runs++;
            const bool ok = player.act(a);
            actTime += std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
            if (!ok) {
                if (verbose)
                    std::printf("  %s: %s\n", toLine(a).c_str(), player.problem.c_str());
                continue;
            }
            // Its choices tried otherwise: each choice point's other
            // answers, the ones before kept (up to the eighth point).
            if (a.choices.size() && todo[k].choices.empty())
                for (size_t c = 0; c < a.choices.size() && c < 8; c++)
                    for (int alt = 0; alt < a.offered[c]; alt++) {
                        if (alt == a.choices[c])
                            continue;
                        Action v = todo[k];
                        v.choices.assign(a.choices.begin(), a.choices.begin() + long(c));
                        v.choices.push_back(alt);
                        todo.push_back(v);
                    }
            // And after a wait, if it tested the timer and waiting would
            // change what it found (Brent's "It's done" 30 seconds on).
            if (todo[k].wait == 0)
                for (const auto &[clause, held] : player.tested) {
                    const size_t at = clause.find("timer ");
                    if (at == std::string::npos)
                        continue;
                    const std::string n = clause.substr(at + 6);
                    const int need = n.empty() || (n[0] != '<' && n[0] != '>') ? 0 : std::atoi(n.c_str() + 1) + 1;
                    const float clock = player.page().gameState().clock;
                    if (need > 0 && clock < float(need)) {
                        Action v = todo[k];
                        v.wait = need - int(clock);
                        todo.push_back(v);
                        break;
                    }
                }
            // And with a click while it ran, on each thing that could be
            // clicked then.
            if (todo[k].then.empty())
                for (const std::string &id : player.inBetween) {
                    Action v = todo[k];
                    v.choices = a.choices;
                    v.then = id.substr(id.find('|') + 1);
                    todo.push_back(v);
                }
            const ScenePage::GameStatus st = player.page().status();
            if (player.page().inMenu() && !player.credits())
                continue; // a menu: not the way on
            // The player hidden everywhere once it's all over: a dead end
            // (And Then There Were None's Wargrave in 4A hides Narracott,
            // and the line that shows him again was cut from the table:
            // he couldn't be clicked again, the embrocation of 6C not
            // used on him).
            if (const GameInfo *g = player.page().gameState().game;
                g && g->overlay && player.page().gameState().tags.count(std::string("hide_") + g->talk.player))
                continue;
            const std::set<std::string> f = player.features(false);
            const std::string key = joinFeatures(f);
            if (verbose && key != node.key) {
                // What it changed.
                const std::vector<std::string> before = split(node.key, '\n');
                const std::vector<std::string> after = split(key, '\n');
                std::string d;
                for (const std::string &x : before)
                    if (std::find(after.begin(), after.end(), x) == after.end())
                        d += " -[" + x + "]";
                for (const std::string &x : after)
                    if (std::find(before.begin(), before.end(), x) == before.end())
                        d += " +[" + x + "]";
                std::printf("    diff %s:%s\n", toLine(a).c_str(), d.c_str());
            }
            if (key == node.key && a.then.empty())
                deadRuns[memoKey] = player.tested, deadCount++;
            int novel = 0;
            for (const std::string &s : player.features(true))
                if (s.rfind("timer ", 0) != 0 && seenFeatures.insert(s).second)
                    novel++; // (not the time waited: that's never a reason to go on)
            // For a game with its own inventory, something clickable never
            // seen in the scene before is new too (And Then There Were
            // None's projector bulb, which shows once the drawers above it
            // are shut).
            std::vector<std::string> clickNew;
            if (const GameInfo *g = player.page().gameState().game; g && g->overlay)
                for (const std::string &c : player.page().clickables())
                    if (seenFeatures.insert("can " + st.scene + "|" + c).second)
                        novel++, clickNew.push_back(c);
            if (!seenKeys.insert(key).second)
                continue;
            steps.push_back({node.path, a});
            const size_t at = steps.size() - 1;
            if (verbose || novel)
                std::printf("  [%d] %s -> %s%s (+%d new)\n", expansions, toLine(a).c_str(), st.scene.c_str(),
                            st.act != fromAct ? (" ACT " + st.act).c_str() : "", novel);
            bool reached = false;
            if (!goal.empty())
                for (const std::string &s : player.features(true))
                    reached |= s.find(goal) != std::string::npos;
            if (reached) {
                // The state asked for (-goal): the way there, and stop.
                std::vector<Action> all = committed;
                const std::vector<Action> more = pathOf(at);
                all.insert(all.end(), more.begin(), more.end());
                writePlaythrough(solveTo, all);
                std::printf("reached %s after %zu actions\n", goal.c_str(), all.size());
                return 0;
            }
            if (player.credits() || actRank(st.act) > actRank(fromAct)) {
                // On to the next act (or the end): the way here kept, the
                // search begun again from here.
                const std::vector<Action> more = pathOf(at);
                committed.insert(committed.end(), more.begin(), more.end());
                if (player.credits()) {
                    writePlaythrough(solveTo, committed);
                    std::printf("the credits, after %zu actions\n", committed.size());
                    return 0;
                }
                levels.clear();
                actStory.clear();
                deadEnds.clear();
                deadStory.clear();
                reset();
                advanced = true;
                break;
            }
            noteTested(player.tested);
            for (const std::string &x : split(node.key, '\n'))
                if (storyTag(x) && !f.count(x)) {
                    const std::string name = tagName(x);
                    if (std::none_of(f.begin(), f.end(),
                                     [&](const std::string &y) { return storyTag(y) && tagName(y) == name; }))
                        switches.insert(name);
                }
            std::vector<std::string> newToAct;
            for (const std::string &x : f)
                if (storyFeature(x) && !actStory.count(storyOf(x)) && !deadStory.count(storyOf(x)) &&
                    !(storyTag(x) && switches.count(tagName(x))))
                    newToAct.push_back(storyOf(x));
            bool further = climb && !newToAct.empty() && !deadEndHas(storyOutline(f));
            const GameInfo *counting = player.page().gameState().game;
            if (further && counting && counting->flow.countedCompletion && player.goalsMet() <= rootGoals) {
                // Put off, and still new: not had till it's climbed to. Of
                // those put off, the nearest the root (the engine's parts, a
                // use each, before a tube across the village).
                std::vector<Action> more = pathOf(at);
                if (!candidate.set)
                    candidate = {true, player.snapshot(), std::move(more), newToAct, actStory, levelExpansions};
                else if (more.size() < candidate.more.size())
                    candidate = {true, player.snapshot(), std::move(more), newToAct, actStory, candidate.found};
                further = false;
                newToAct.clear();
            }
            if (further)
                levels.push_back({committed, rootSave, actStory, newToAct, deadStory, deadEnds.size()});
            actStory.insert(newToAct.begin(), newToAct.end());
            if (further) {
                // Further on: the new root.
                const std::vector<Action> more = pathOf(at);
                committed.insert(committed.end(), more.begin(), more.end());
                reset();
                advanced = true;
                break;
            }
            Node n;
            n.save = player.snapshot();
            n.path = at;
            n.key = key;
            n.progress = progressOf(f);
            n.depth = node.depth + 1;
            // Its novelty: anything (a tag's value, an item, a scene seen,
            // the scene come from) never had before in this scene; a state
            // with none waits till the others are done.
            // (Not the conversations' progress: hearing a choice otherwise
            // isn't a reason to look round the whole train again.)
            int novelHere = 0;
            for (const std::string &x : player.features(true))
                if (x.rfind("scene ", 0) != 0 && x.rfind("talk ", 0) != 0 && x.rfind("timer ", 0) != 0 &&
                    (x.rfind("tag ", 0) != 0 || storyTag(x)))
                    novelHere += seenHere.insert(st.scene + "|" + storyOf(x)).second;
            novelHere += int(clickNew.size());
            // A wait as long as a condition asked: what it allows is new.
            novelHere += a.kind == "wait";
            n.tier = novelHere ? 0 : 1;
            for (const Action &next : player.actions())
                n.promise |= next.kind == "use";
            if (n.progress > best.progress)
                best = n;
            frontier.push(std::move(n));
        }
        if (expansions % 20 == 0) {
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
            std::printf("  .. %d expanded, %d runs (%d changed nothing, %d skipped), %zu waiting, %zu states, %.0f s "
                        "(%.0f loading, %.0f playing)\n",
                        expansions, runs, deadCount, skipped, frontier.size(), seenKeys.size(), secs, restoreTime,
                        actTime);
            std::fflush(stdout);
        }
    }
    // Where it got furthest: the way there, and its state.
    {
        const std::vector<Action> way = best.path == SIZE_MAX ? std::vector<Action>() : pathOf(best.path);
        std::printf("furthest (progress %d), after:\n", best.progress);
        for (const Action &a : way)
            std::printf("  %s\n", toLine(a).c_str());
        std::printf("%s", best.key.c_str());
        std::vector<Action> all = committed;
        all.insert(all.end(), way.begin(), way.end());
        writePlaythrough(solveTo + ".furthest", all);
    }
    std::printf("stopped: %s after %d expansions\n", frontier.empty() ? "nothing left to try" : "the budget spent",
                expansions);
    return 1;
}

} // namespace reluva::awe
