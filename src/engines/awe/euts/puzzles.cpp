// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Evil Under the Sun's puzzle screens (a scene's PUZZ record), run by
// ScenePage's puzzle hooks: the Finger of Suspicion in Poirot's flat
// (euts.exe 0x40e100), where the finger points at the action to take
// with the suspect whose card is put in its dish; the chemist's bench
// (0x407610), where a sample's tube is put to a chapter of the book. See
// docs/engines/awe/games/euts/systems/fingerboard.md and chemistry.md.

#include "engines/awe/euts/puzzles.h"

#include "engines/awe/formats/tables.h"
#include "engines/awe/game/interface_draw.h"
#include "engines/awe/game/scene_page.h"
#include "engines/awe/game/script.h"

#include "common/fs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace reluva::awe {

using euts::ChemistrySet;
using euts::FingerBoard;
using interface_draw::blend;

namespace {

constexpr float kDegree = 0.0174533f;

// Each tube's right chapter of The Chemist's Friend, by the tube's number
// (0x48ce12).
constexpr int kChapters[11] = {0, 3, 2, 5, 3, 1, 2, 3, 4, 2, 5};

// The cards' order, which the table's names are looked up in (0x40ed20).
const char *const kSuspects[FingerBoard::kCards] = {
    "gladys", "hilary", "henry", "rosamund", "christine", "barry", "george", "carrie", "oakley", "emily",  "kenneth",
    "linda",  "lane",   "north", "patrick",  "arlena",    "will",  "albert", "horace", "weston", "hughes",
};

// Where a card can lie (SetRect in 0x40e100): pile A, pile B, the dish's
// bed. One at rest is drawn 4 left and 3 up of its rectangle.
struct Rect {
    int l;
    int t;
    int r;
    int b;
};
constexpr Rect kPlaces[3] = {{55, 531, 245, 650}, {55, 378, 245, 496}, {550, 266, 742, 387}};

// The overlap of two rectangles, 0 if they don't touch (IntersectRect).
int overlap(const Rect &a, const Rect &b) {
    const int w = std::min(a.r, b.r) - std::max(a.l, b.l);
    const int h = std::min(a.b, b.b) - std::max(a.t, b.t);
    return w > 0 && h > 0 ? w * h : 0;
}

// The degrees from one whole angle to another going one way, a whole
// turn if they're the same (0x40f890).
int stepsBetween(int clockwise, int from, int to) {
    int n = 0;
    do {
        from = clockwise ? (from + 1 == 360 ? 0 : from + 1) : (from - 1 < 0 ? 359 : from - 1);
        n++;
    } while (from != to);
    return n;
}

// A picture with its alpha scaled, for one drawn turned and faded.
image::Image faded(const image::Image &img, int alpha) {
    image::Image out = img;
    for (size_t i = 3; i < out.rgba.size(); i += 4)
        out.rgba[i] = uint8_t(out.rgba[i] * alpha / 255);
    return out;
}

} // namespace

const Table &ScenePage::fingerTable() const {
    // Read when an act starts (0x40f050, from 0x423ed1), by the act's
    // number; act 8 has none.
    const int act = std::atoi(_state.act.c_str());
    const auto [it, added] = _fingerTables.try_emplace(act);
    if (added) {
        std::vector<uint8_t> data;
        if (!_ctx.files.read("text/fos/act" + std::to_string(act) + ".txt", data)) {
            // act6.txt was saved with each line's end doubled into CR LF
            // NUL CR LF NUL; as UTF-16 that leaves two stray characters on
            // every line, taken here as the line's end.
            static const uint8_t kDoubled[] = {0x0d, 0x0a, 0x00, 0x0d, 0x0a, 0x00};
            if (std::search(data.begin(), data.end(), std::begin(kDoubled), std::end(kDoubled)) != data.end()) {
                std::vector<uint8_t> fixed;
                for (size_t i = 0; i < data.size(); i++) {
                    if (data[i] == 0x0d && i + 1 < data.size() && data[i + 1] == 0x0a)
                        continue;
                    fixed.push_back(data[i]);
                }
                data = std::move(fixed);
            }
            it->second = parseTable(decodeText(data));
        }
    }
    return it->second;
}

bool ScenePage::fingerHints() const {
    // 0x40f200: any row of the act's that holds, whether or not its name
    // has a card.
    const Table &t = fingerTable();
    for (size_t r = 0; r < t.rows.size(); r++)
        if (testCondition(t.cell(r, 2), _state))
            return true;
    return false;
}

void ScenePage::openFinger() {
    _finger = std::make_unique<FingerBoard>();
    FingerBoard &f = *_finger;
    auto withName = [&](const std::string &name) -> const Ac2Record * {
        for (const Ac2Record *o : _scene.objects())
            if (fs::toLower(o->text("file")).find(name) != std::string::npos)
                return o;
        return nullptr;
    };
    for (int i = 0; i < FingerBoard::kCards; i++)
        f.cards[size_t(i)] = withName(kSuspects[i]);
    f.dish = withName("dish.png");
    f.magnet = withName("magnet01.png");
    f.magnetHeld = withName("magnet02.png");
    // Dealt (0x40ed20): the cards of the rows that hold now, once each,
    // the first row's on top of pile A.
    const Table &t = fingerTable();
    std::vector<int> dealt;
    for (size_t r = 0; r < t.rows.size(); r++) {
        if (!testCondition(t.cell(r, 2), _state))
            continue;
        const std::string name = fs::toLower(t.cell(r, 0));
        int card = -1;
        for (int i = 0; i < FingerBoard::kCards && card < 0; i++)
            if (f.cards[size_t(i)] && !name.empty() &&
                fs::toLower(f.cards[size_t(i)]->text("file")).find(name) != std::string::npos)
                card = i;
        if (card < 0)
            logScript("WARNING - Invalid FOS name " + name); // 0x40ef76: stephen has no card
        else if (std::find(dealt.begin(), dealt.end(), card) == dealt.end())
            dealt.push_back(card);
    }
    f.piles[0].assign(dealt.rbegin(), dealt.rend());
    if (f.dish) {
        // Turned about its middle (+0x40, +0x44), where it was left.
        const image::Image &img = picture(f.dish->text("file"));
        PictureOverride p;
        p.x = f.dish->f("x"), p.y = f.dish->f("y");
        p.depth = f.dish->f("depth") != 0 ? f.dish->f("depth") : f.dish->f("z");
        p.cx = float(img.w / 2), p.cy = float(img.h / 2);
        p.roll = f.dish->f("roll");
        _overrides[f.dish] = p;
        f.angle = p.roll / kDegree;
    }
}

void ScenePage::fingerClick(int x, int y) {
    // 0x40e840.
    FingerBoard &f = *_finger;
    if (f.spin == 2) {
        // 0x40f440: the pointing done, the card back on its pile, fading
        // out of the dish.
        f.piles[size_t(f.from)].push_back(f.onDish);
        f.spin = 0;
        f.fade = 255;
        draw();
    }
    if (f.held >= 0 || f.spin != 0 || f.fade > 0 || f.move.card >= 0)
        return;
    for (int p = 0; p < 2; p++) {
        const Rect &r = kPlaces[p];
        if (f.piles[size_t(p)].empty() || x < r.l || x >= r.r || y < r.t || y >= r.b)
            continue;
        f.held = f.piles[size_t(p)].back();
        f.piles[size_t(p)].pop_back();
        f.from = p;
        f.grabX = float(x - r.l), f.grabY = float(y - r.t);
        playSound("card1");
        draw();
        return;
    }
}

void ScenePage::fingerRelease(int x, int y) {
    // 0x40e970.
    FingerBoard &f = *_finger;
    if (f.magnetState == 1 && f.magnet) {
        // Back to the desk in a tenth of a second; the finger stays
        // where the magnet left it (0x40e978).
        f.magnetState = 2;
        f.magnetMove.fromX = float(x) - f.grabX, f.magnetMove.fromY = float(y) - f.grabY;
        f.magnetMove.toX = f.magnet->f("x"), f.magnetMove.toY = f.magnet->f("y");
        f.magnetMove.t = 1, f.magnetMove.speed = 10;
        if (f.dish)
            f.angle = _overrides[f.dish].roll / kDegree;
    }
    if (f.held < 0)
        return;
    const image::Image &img = picture(f.cards[size_t(f.held)]->text("file"));
    const float left = float(x) - f.grabX;
    const float top = float(y) - f.grabY;
    const Rect card{int(left), int(top), int(left + float(img.w)), int(top + float(img.h))};
    FingerBoard::Move &m = f.move;
    m.card = f.held;
    m.fromX = left, m.fromY = top;
    m.t = 1, m.speed = 10, m.turn = 0;
    if (overlap(card, kPlaces[2])) {
        // Into the dish, turning to the finger; Poirot's words, then the
        // spin.
        m.to = 2;
        m.turn = std::fmod(f.angle, 360.0f);
        if (m.turn > 180)
            m.turn -= 360;
        else if (m.turn < -180)
            m.turn += 360;
        _runner->run("talk com_flatfinger 1, action spin");
    } else {
        // The pile it covers more of, else back where it came from, a
        // little slower.
        const int a = overlap(card, kPlaces[0]);
        const int b = overlap(card, kPlaces[1]);
        m.to = b > a ? 1 : a > 0 ? 0 : f.from;
        if (a == 0 && b == 0)
            m.speed = 7;
    }
    m.toX = float(kPlaces[m.to].l - 4), m.toY = float(kPlaces[m.to].t - 3);
    f.held = -1;
    playSound("card2");
    draw();
}

void ScenePage::fingerAction(const std::string &word) {
    // 0x40f270.
    FingerBoard &f = *_finger;
    if (word == "spin") {
        // 0x40f320: one to four swings, each way in turn, then one to the
        // answer.
        f.spin = 1;
        f.steps = 0;
        fingerAnswer(); // its number thrown away, as the game does
        f.swings = puzzleRand() % 4 + 1;
        f.clockwise = puzzleRand() & 1;
        f.target = float(puzzleRand() % 360);
        f.length = stepsBetween(f.clockwise, int(f.angle), int(f.target));
        f.done = 0;
        f.speed = 25;
        startSound("finger", true);
    } else if (word == "endspin") {
        f.spin = 2;
    } else if (word == "magnet" && f.magnet) {
        // 0x40f2ac.
        f.magnetState = 1;
        _shownNow[f.magnet] = false;
        f.grabX = float(_lastMouseX) - f.magnet->f("x");
        f.grabY = float(_lastMouseY) - f.magnet->f("y");
        draw();
    }
}

void ScenePage::fingerAnswer() {
    // 0x40f740: the act's first row for the dish's card that holds; its
    // action's place on the dial, a few degrees either way.
    FingerBoard &f = *_finger;
    static const std::pair<const char *, float> kActions[] = {
        {"talk", 270}, {"observe", 52}, {"assist", 342}, {"eavesdrop", 200}, {"search", 127},
    };
    const Table &t = fingerTable();
    const std::string card = f.onDish >= 0 ? fs::toLower(f.cards[size_t(f.onDish)]->text("file")) : "";
    for (size_t r = 0; r < t.rows.size(); r++) {
        const std::string name = fs::toLower(t.cell(r, 0));
        if (card.empty() || name.empty() || card.find(name) == std::string::npos ||
            !testCondition(t.cell(r, 2), _state))
            continue;
        for (const auto &[action, angle] : kActions)
            if (fs::toLower(t.cell(r, 1)) == action)
                f.target = angle;
        break;
    }
    if (puzzleRand() & 1)
        f.target += float(puzzleRand() % 6);
    else
        f.target -= float(puzzleRand() % 6);
    // With no row that holds, the last swing's mark plus the few
    // degrees, which can pass 359 and never be reached in the game.
    f.target = std::fmod(f.target + 360, 360.0f);
}

void ScenePage::endSpin() {
    // 0x40f3e0.
    FingerBoard &f = *_finger;
    f.spin = 0;
    stopSound("finger");
    playSound("fosbell");
    _runner->run("tag acthintcount +1, talk com_flatfinger 2, action endspin");
}

void ScenePage::fingerUpdate(float seconds) {
    // 0x40e2c0.
    FingerBoard &f = *_finger;
    bool changed = f.held >= 0 || f.magnetState == 1;
    if (f.move.card >= 0) {
        f.move.t -= seconds * f.move.speed;
        if (f.move.t <= 0) {
            // 0x40f8d0.
            if (f.move.to == 2)
                f.onDish = f.move.card;
            else
                f.piles[size_t(f.move.to)].push_back(f.move.card);
            f.move.card = -1;
        }
        changed = true;
    }
    if (f.magnetState == 2) {
        f.magnetMove.t -= seconds * f.magnetMove.speed;
        if (f.magnetMove.t <= 0) {
            f.magnetState = 0;
            _shownNow[f.magnet] = true;
        }
        changed = true;
    }
    if (f.fade > 0) {
        f.fade -= seconds * 500;
        if (f.fade <= 0)
            f.fade = 0, f.onDish = -1;
        changed = true;
    }
    if (f.magnetState == 1 && f.dish) {
        // 0x40f4a0: the finger 90 degrees clockwise of the mouse, seen
        // from the dish's middle.
        PictureOverride &p = _overrides[f.dish];
        p.roll = std::atan2(float(_lastMouseX) - (p.x + p.cx), float(_lastMouseY) - (p.y + p.cy));
    }
    if (f.spin == 1) {
        // 0x40f530: whole degrees, as many as the speed has gathered.
        f.steps += seconds * f.speed;
        const int target = int(f.target);
        while (f.steps >= 1) {
            f.angle += f.clockwise ? 1.0f : -1.0f;
            if (!f.clockwise && f.angle < 0)
                f.angle = 359;
            else if (f.clockwise && f.angle == 360)
                f.angle = 0;
            f.done++;
            if (int(f.angle) == target)
                break;
            f.steps -= 1;
        }
        if (f.dish)
            _overrides[f.dish].roll = f.angle * kDegree;
        if (int(f.angle) == target) {
            if (f.swings > 0) {
                f.clockwise ^= 1;
                if (--f.swings == 0)
                    fingerAnswer();
                else
                    f.target = float(puzzleRand() % 360);
                f.length = stepsBetween(f.clockwise, int(f.angle), int(f.target));
                f.done = 0;
            } else {
                endSpin();
            }
        }
        // Up from 25 degrees a second over a swing's first 25, down over
        // its last 25, else 100.
        const int left = f.length - f.done;
        f.speed = f.done < 25 ? float(100 - 3 * (25 - f.done)) : left < 25 ? float(100 - 3 * (25 - left)) : 100;
        changed = true;
    }
    if (changed)
        draw();
}

void ScenePage::drawFinger() {
    // 0x40e3b0: the piles, the dish's card, the one moving or held, the
    // magnet.
    const FingerBoard &f = *_finger;
    auto image = [&](int card) -> const image::Image & { return picture(f.cards[size_t(card)]->text("file")); };
    const int fade = int(f.fade);
    for (int p = 0; p < 2; p++) {
        const std::vector<int> &pile = f.piles[size_t(p)];
        const int x = kPlaces[p].l - 4;
        const int y = kPlaces[p].t - 3;
        if (fade > 0 && f.from == p && !pile.empty()) {
            // The card coming back shows through as it leaves the dish.
            if (pile.size() > 1)
                blend(_ctx.screen, image(pile[pile.size() - 2]), x, y, 255);
            blend(_ctx.screen, image(pile.back()), x, y, 255 - fade);
        } else if (!pile.empty()) {
            blend(_ctx.screen, image(pile.back()), x, y, 255);
        }
    }
    // Turned about its middle, so about the dish's.
    auto turned = [&](const image::Image &img, float x, float y, float degrees, int alpha) {
        const float roll = degrees * kDegree;
        const float cx = float(img.w / 2);
        const float cy = float(img.h / 2);
        SpriteTransform t;
        t.roll = roll;
        t.x = x + cx - (cx * std::cos(roll) - cy * std::sin(roll));
        t.y = y + cy - (cx * std::sin(roll) + cy * std::cos(roll));
        drawSprite(_ctx.screen, alpha < 255 ? faded(img, alpha) : img, t, false);
    };
    if (f.onDish >= 0)
        turned(image(f.onDish), float(kPlaces[2].l - 4), float(kPlaces[2].t - 3), f.angle, fade > 0 ? fade : 255);
    if (f.move.card >= 0) {
        const FingerBoard::Move &m = f.move;
        turned(image(m.card), m.t * m.fromX + (1 - m.t) * m.toX, m.t * m.fromY + (1 - m.t) * m.toY, (1 - m.t) * m.turn,
               255);
    }
    if (f.held >= 0)
        blend(_ctx.screen, image(f.held), int(float(_lastMouseX) - f.grabX), int(float(_lastMouseY) - f.grabY), 255);
    if (f.magnetState != 0 && f.magnetHeld) {
        const image::Image &img = picture(f.magnetHeld->text("file"));
        if (f.magnetState == 1) {
            blend(_ctx.screen, img, int(float(_lastMouseX) - f.grabX), int(float(_lastMouseY) - f.grabY), 255);
        } else {
            const FingerBoard::Move &m = f.magnetMove;
            blend(_ctx.screen, img, int(m.t * m.fromX + (1 - m.t) * m.toX), int(m.t * m.fromY + (1 - m.t) * m.toY),
                  255);
        }
    }
}

// The chemist's bench.

void ScenePage::showTube(int tube, bool shown) {
    char name[16];
    std::snprintf(name, sizeof name, "tube%02d_full", tube);
    for (const Ac2Record *o : _scene.objects())
        if (fs::toLower(o->text("file")).find(name) != std::string::npos) {
            _shownNow[o] = shown;
            return;
        }
}

bool ScenePage::chemistryCondition(const std::string &word) const {
    // 0x407910: a tube taken up one at a time, put to a chapter without
    // an item in hand; no other word holds.
    const ChemistrySet &c = *_chemistry;
    if (word == "tube")
        return c.tube == 0;
    if (word == "chapter")
        return c.tube > 0 && _state.held.empty();
    return false;
}

void ScenePage::chemistryAction(const std::string &word, const std::string &arg) {
    // 0x407740.
    ChemistrySet &c = *_chemistry;
    const int n = std::atoi(arg.c_str());
    if (word == "tube") {
        c.tube = n;
        if (n > 0) {
            showTube(n, false);
            playSound(puzzleRand() & 1 ? "testtube1" : "testtube2");
        }
        draw();
    } else if (word == "chapter" && c.tube > 0 && c.tube <= 10) {
        const int tube = c.tube;
        c.tube = 0;
        if (n != kChapters[tube]) {
            // "Not in that chapter": the tube back on the rack, to be
            // tried again.
            showTube(tube, true);
            _runner->run("talk gen_tests 2");
            draw();
            return;
        }
        // Tested: the tube gone from the rack, Poirot's verdict, and the
        // act's count for the tests it needs (act 6 the powder; act 5
        // six of the others).
        char run[160];
        std::snprintf(run, sizeof run,
                      "tag chemtest%02d +1, fade out, update, movie poirottests inscene, fade in, talk gen_tests %d",
                      tube, tube + 2);
        std::string script = run;
        if (tube == 1)
            script += ", tag act6chemtest +1";
        else if (tube != 5 && tube != 8 && tube != 10)
            script += ", tag act5chemtest +1";
        _runner->run(script);
    }
}

} // namespace reluva::awe
