// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Evil Under the Sun's puzzle screens (a scene's PUZZ record), run by
// ScenePage's puzzle hooks: the Finger of Suspicion in Poirot's flat
// (euts.exe 0x40e100), where the finger points at the action to take
// with the suspect whose card is put in its dish; the chemist's bench
// (0x407610), where a sample's tube is put to a chapter of the book; the
// map (0x425fd0), where the suspects' pins move to a time of the
// morning; the telephone (0x434c50) and the sea tractor's ride
// (0x438310); the torn letter (0x43fff0) and Linda's puzzle box
// (0x434e70). See docs/engines/awe/games/euts/systems/fingerboard.md,
// chemistry.md, timeline.md and puzzles.md.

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
using euts::Letter;
using euts::Phone;
using euts::RingBox;
using euts::Timeline;
using interface_draw::blend;

namespace {

constexpr float kDegree = 0.0174533f;

// Each tube's right chapter of The Chemist's Friend, by the tube's number
// (0x48ce12).
constexpr int kChapters[11] = {0, 3, 2, 5, 3, 1, 2, 3, 4, 2, 5};

// The telephone's code (0x491884): GENIUS on the dial's letters.
constexpr int kPhoneCode[6] = {4, 3, 6, 4, 8, 7};

// The torn letter's grid (0x43fff0): five pieces a row, from (235, 14).
constexpr int kLetterX = 235;
constexpr int kLetterY = 14;
constexpr int kLetterW = 111;
constexpr int kLetterH = 105;

// The puzzle box's combination (0x4353c0), the signs under the pointer
// from the inner ring out: Aries, Capricorn, Sagittarius, Sagittarius,
// the four birthdays on Miss Porter's index cards.
constexpr std::array<int, RingBox::kRings> kRingCode = {0, 9, 8, 8};

// For tools: a press and a let go of the mouse.
void pressAt(ScenePage &page, int x, int y) {
    for (const EventType type : {EventType::kMouseDown, EventType::kMouseUp}) {
        Event ev;
        ev.type = type;
        ev.mouseX = x, ev.mouseY = y;
        ev.button = MouseButton::kLeft;
        ev.clicks = type == EventType::kMouseDown ? 1 : 0;
        page.handleEvent(ev);
    }
}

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
            // every line, taken here as the line's end. The game keeps them
            // on the conditions (0x43f6ed), which then never test as
            // written (docs/engines/awe/games/euts/KNOWN_DIFFERENCES.md).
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

// The map.

namespace {

// A row's pin where it stands now: moved, or where the scene put it.
template<typename Overrides>
void pinPlace(const Overrides &overrides, const Ac2Record &pin, float &x, float &y) {
    if (const auto it = overrides.find(&pin); it != overrides.end())
        x = it->second.x, y = it->second.y;
    else
        x = pin.f("x"), y = pin.f("y");
}

// The minute hand's angle, the hour hand's, at a time, in degrees
// clockwise from twelve (0x426e10).
float minuteAngle(const Timeline &t, int column) {
    return float(t.minutes[size_t(column)]) * 6;
}
float hourAngle(const Timeline &t, int column) {
    return float(t.minutes[size_t(column)]) * 0.5f + float(t.hours[size_t(column)]) * 30;
}

} // namespace

void ScenePage::openTimeline() {
    // 0x425fd0, on each visit.
    _timeline = std::make_unique<Timeline>();
    Timeline &t = *_timeline;
    auto withName = [&](const std::string &name, int n = 0) -> const Ac2Record * {
        for (const Ac2Record *o : _scene.objects())
            if (fs::toLower(o->text("file")).find(name) != std::string::npos && n-- == 0)
                return o;
        return nullptr;
    };
    t.minuteHand = withName("minutehand");
    t.hourHand = withName("hourhand");
    t.leftKey = withName("leftkey");
    t.rightKey = withName("rightkey");
    for (const Ac2Record *hand : {t.minuteHand, t.hourHand}) {
        if (!hand)
            continue;
        // Turned about their middles (146 by 146: 73, 73).
        const image::Image &img = picture(hand->text("file"));
        PictureOverride p;
        p.x = hand->f("x"), p.y = hand->f("y");
        p.depth = hand->f("depth") != 0 ? hand->f("depth") : hand->f("z");
        p.cx = float(img.w / 2), p.cy = float(img.h / 2);
        _overrides[hand] = p;
    }
    // The keys still, at their first frames.
    rewindLoop(t.leftKey);
    rewindLoop(t.rightKey);
    const auto tag = _state.tags.find("map_time");
    t.now = tag == _state.tags.end() ? 0 : tag->second;
    // Timeline.txt (0x426890): after Name, Color and Condition, the
    // header's 21 times "H:MM"; each row's 21 places "x, y". Each row's
    // pin is the scene's next of its colour.
    const Table &table = itemTable("Timeline.txt");
    for (size_t c = 0; c < Timeline::kTimes; c++) {
        const std::string &time = c + 3 < table.headings.size() ? table.headings[c + 3] : std::string();
        if (const size_t colon = time.find(':'); colon != std::string::npos) {
            t.hours[c] = std::atoi(time.c_str());
            t.minutes[c] = std::atoi(time.c_str() + colon + 1);
        }
    }
    std::map<std::string, int> ofColour;
    for (size_t r = 0; r < table.rows.size() && t.rows.size() < Timeline::kRows; r++) {
        Timeline::Row row;
        row.name = table.cell(r, 0);
        row.condition = table.cell(r, 2);
        for (int c = 0; c < Timeline::kTimes; c++) {
            const std::string &place = table.cell(r, c + 3);
            const size_t comma = place.find(',');
            row.x[size_t(c)] = float(std::atoi(place.c_str()));
            row.y[size_t(c)] = comma == std::string::npos ? 0 : float(std::atoi(place.c_str() + comma + 1));
        }
        const std::string colour = fs::toLower(table.cell(r, 1));
        if (colour == "red" || colour == "green" || colour == "blue" || colour == "yellow" || colour == "black")
            row.pin = withName("pin_" + colour, ofColour[colour]++);
        t.rows.push_back(std::move(row));
    }
    // Before act 5 the pins wait in the frame's row, the hands at twelve.
    if (std::atoi(_state.act.c_str()) >= 5)
        setTime(t.now);
}

void ScenePage::setTime(int column) {
    // 0x426e10: the pins of the people whose whereabouts are known, the
    // hands, and the tag.
    Timeline &t = *_timeline;
    column = std::clamp(column, 0, Timeline::kTimes - 1);
    for (const Timeline::Row &row : t.rows) {
        if (!row.pin || !testCondition(row.condition, _state))
            continue;
        PictureOverride &p = _overrides[row.pin];
        p.x = row.x[size_t(column)], p.y = row.y[size_t(column)];
        // Its z set to its y (0x426e10), the depth by z when it has none
        // (0x413030): a pin lower on the map drawn over one above it.
        p.depth = row.pin->f("depth") != 0 ? row.pin->f("depth") : p.y;
    }
    t.now = column;
    if (t.minuteHand)
        _overrides[t.minuteHand].roll = minuteAngle(t, column) * kDegree;
    if (t.hourHand)
        _overrides[t.hourHand].roll = hourAngle(t, column) * kDegree;
    _state.tags["map_time"] = column;
}

int ScenePage::timelinePin(int x, int y) const {
    // 0x426f20: the middle 16 by 16 of a pin's 32, whether it has moved
    // or not.
    const Timeline &t = *_timeline;
    for (size_t r = 0; r < t.rows.size(); r++) {
        if (!t.rows[r].pin)
            continue;
        float px = 0;
        float py = 0;
        pinPlace(_overrides, *t.rows[r].pin, px, py);
        if (x >= int(px + 8) && x < int(px + 24) && y >= int(py + 8) && y < int(py + 24))
            return int(r);
    }
    return -1;
}

bool ScenePage::timelineCondition(const std::string &word) const {
    // 0x426810: the keys from act 5 on, not while winding, to the ends.
    const Timeline &t = *_timeline;
    if (t.timer > 0 || std::atoi(_state.act.c_str()) < 5)
        return false;
    if (word == "prev")
        return t.now > 0;
    if (word == "next")
        return t.now < Timeline::kTimes - 1;
    return false;
}

void ScenePage::timelineAction(const std::string &word) {
    // 0x426750: the key turns while the clock winds a second.
    Timeline &t = *_timeline;
    if (word != "prev" && word != "next")
        return;
    pauseLoop(word == "prev" ? t.leftKey : t.rightKey, false);
    t.target = t.now + (word == "prev" ? -1 : 1);
    t.timer = 1;
    playSound("winding");
}

void ScenePage::timelineClick(int x, int y) {
    // 0x426620: a pin's card shown, the one shown put away.
    Timeline &t = *_timeline;
    if (t.timer > 0)
        return;
    const int hit = timelinePin(x, y);
    if (t.selected >= 0)
        t.rows[size_t(t.selected)].card = 3;
    if (hit >= 0 && hit != t.selected) {
        t.selected = hit;
        t.rows[size_t(hit)].card = 1;
        t.rows[size_t(hit)].scale = 0;
        playSound("card1");
    } else {
        t.selected = -1;
    }
    draw();
}

void ScenePage::timelineUpdate(float seconds) {
    // 0x426240.
    Timeline &t = *_timeline;
    bool changed = false;
    if (t.timer != 0) {
        t.timer -= seconds;
        if (t.timer <= 0) {
            t.timer = 0;
            pauseLoop(t.target < t.now ? t.leftKey : t.rightKey, true);
            setTime(t.target);
        } else {
            const float k = t.timer;
            const size_t from = size_t(t.now);
            const size_t to = size_t(std::clamp(t.target, 0, Timeline::kTimes - 1));
            auto mix = [&](float a, float b) { return (1 - k) * b + k * a; };
            for (const Timeline::Row &row : t.rows) {
                if (!row.pin || !testCondition(row.condition, _state))
                    continue;
                PictureOverride &p = _overrides[row.pin];
                p.x = mix(row.x[from], row.x[to]), p.y = mix(row.y[from], row.y[to]);
                p.depth = row.pin->f("depth") != 0 ? row.pin->f("depth") : p.y; // as above (0x42635b)
            }
            // The minute hand the short way over the hour, or a whole
            // turn for an hour's step.
            float a = minuteAngle(t, int(from));
            float b = minuteAngle(t, int(to));
            if (a == b) {
                if (to < from)
                    a += 360;
                else
                    b = a + 360;
            } else if (b == 0 && to > from) {
                b = 360;
            } else if (a == 0 && to < from) {
                a = 360;
            }
            if (t.minuteHand)
                _overrides[t.minuteHand].roll = mix(a, b) * kDegree;
            if (t.hourHand)
                _overrides[t.hourHand].roll = mix(hourAngle(t, int(from)), hourAngle(t, int(to))) * kDegree;
        }
        changed = true;
    }
    // The cards grow to half size and shrink, a quarter second each way.
    for (Timeline::Row &row : t.rows) {
        if (row.card == 1) {
            row.scale += 2 * seconds;
            if (row.scale >= 0.5f)
                row.scale = 0.5f, row.card = 2;
            changed = true;
        } else if (row.card == 3) {
            row.scale -= 2 * seconds;
            if (row.scale <= 0)
                row.scale = 0, row.card = 0;
            changed = true;
        }
    }
    if (changed)
        draw();
}

void ScenePage::drawTimeline() {
    // 0x426520: a card from its pin's middle, the later rows on top.
    const Timeline &t = *_timeline;
    for (const Timeline::Row &row : t.rows) {
        if (row.card == 0 || !row.pin)
            continue;
        const image::Image &img = picture("locations/poirot.flat/cutouts/card_" + fs::toLower(row.name) + ".png");
        float px = 0;
        float py = 0;
        pinPlace(_overrides, *row.pin, px, py);
        SpriteTransform s;
        s.x = float(int(float(int(px + 16)) - float(img.w) * row.scale * 0.5f));
        s.y = float(int(float(int(py + 16)) - float(img.h) * row.scale * 0.5f));
        s.scaleX = s.scaleY = row.scale;
        drawSprite(_ctx.screen, img, s, false);
    }
}

std::string ScenePage::timelinePortrait() const {
    // 0x426fe0: not while winding.
    const Timeline &t = *_timeline;
    if (t.timer != 0)
        return {};
    const int r = timelinePin(_lastMouseX, _lastMouseY);
    return r < 0 ? std::string()
                 : "locations/poirot.flat/cutouts/cursor_" + fs::toLower(t.rows[size_t(r)].name) + ".tga";
}

// The telephone.

void ScenePage::openPhone() {
    // 0x434c50: the dial's film played once a turn, held at its start.
    _phone = std::make_unique<Phone>();
    Phone &p = *_phone;
    for (const Ac2Record *o : _scene.objects())
        if (fs::toLower(o->text("file")).find("phonedial") != std::string::npos) {
            p.dial = o;
            break;
        }
    if (const auto it = _loops.find(p.dial); it != _loops.end())
        it->second.once = true;
    rewindLoop(p.dial);
}

void ScenePage::phoneAction(const std::string &word, const std::string &arg) {
    // 0x434d10: a right digit turns the dial; a wrong one starts the code
    // again, without counting as its first.
    Phone &p = *_phone;
    if (p.turning || word != "dial")
        return;
    if (p.right < 6 && std::atoi(arg.c_str()) == kPhoneCode[p.right]) {
        pauseLoop(p.dial, false);
        p.right++;
        p.turning = true;
    } else {
        p.right = 0;
        _runner->run("talk 8ahpf c");
    }
}

void ScenePage::phoneUpdate() {
    // 0x434da0: the dial back at rest after its last frame; the sixth
    // brings Poirot's last words and the end of the game.
    Phone &p = *_phone;
    if (!p.turning || !loopEnded(p.dial))
        return;
    p.turning = false;
    rewindLoop(p.dial);
    if (p.right == 6)
        _runner->run("talk 8ahpf d");
    draw();
}

// The torn letter.

void ScenePage::openLetter() {
    // 0x43fff0: the pieces where they were left; the first time,
    // shuffled, each cell given a piece not yet placed.
    _letter = std::make_unique<Letter>();
    Letter &l = *_letter;
    char name[24];
    for (int i = 0; i < Letter::kPieces; i++) {
        std::snprintf(name, sizeof name, "paper%02d.png", i + 1);
        l.pieces[size_t(i)] = objectWithFile(name);
    }
    const bool kept = _state.tags.count("tornletter_01") != 0;
    std::array<bool, Letter::kPieces> used{};
    for (int i = 0; i < Letter::kPieces; i++) {
        std::snprintf(name, sizeof name, "tornletter_%02d", i + 1);
        int piece = 0;
        if (kept) {
            piece = std::clamp(_state.tags[name], 0, Letter::kPieces - 1);
        } else {
            do
                piece = puzzleRand() % Letter::kPieces;
            while (used[size_t(piece)]);
            used[size_t(piece)] = true;
            _state.tags[name] = piece;
        }
        l.cell[size_t(i)] = piece;
    }
    for (int i = 0; i < Letter::kPieces; i++)
        placeLetterPiece(i);
}

void ScenePage::placeLetterPiece(int cell) {
    const Letter &l = *_letter;
    const Ac2Record *o = l.pieces[size_t(l.cell[size_t(cell)])];
    if (!o)
        return;
    PictureOverride &p = _overrides[o];
    p.x = float(kLetterX + kLetterW * (cell % 5));
    p.y = float(kLetterY + kLetterH * (cell / 5));
    p.depth = o->f("depth") != 0 ? o->f("depth") : o->f("z");
    p.colour = {1, 1, 1, 1};
}

void ScenePage::letterClick(int x, int y) {
    // 0x4401d0: a cell picked, then another to swap it with; the same one
    // again lets it go.
    Letter &l = *_letter;
    if (l.solved || l.t > 0 || x < kLetterX || y < kLetterY)
        return;
    const int col = (x - kLetterX) / kLetterW;
    const int row = (y - kLetterY) / kLetterH;
    if (col >= 5 || row >= 7)
        return;
    const int cell = row * 5 + col;
    auto piece = [&](int c) { return l.pieces[size_t(l.cell[size_t(c)])]; };
    if (l.selected == cell) {
        _overrides[piece(cell)].colour = {1, 1, 1, 1};
        l.selected = -1;
    } else if (l.selected < 0) {
        l.selected = cell;
        // Its fourth float is set to 0.75 too, but the draw takes alpha
        // from the picture itself (0x439275): pink, opaque.
        _overrides[piece(cell)].colour = {1, 0.75f, 1, 1};
    } else {
        _overrides[piece(l.selected)].colour = {1, 1, 1, 1};
        l.other = cell;
        l.t = 1;
        // The two slide over the others: the game draws them after the
        // scene while they move.
        _overrides[piece(l.selected)].depth = 1e6f;
        _overrides[piece(cell)].depth = 1e6f;
        const char *const sounds[3] = {"slidepuzzle1", "slidepuzzle2", "slidepuzzle3"};
        playSound(sounds[puzzleRand() % 3]);
    }
    draw();
}

void ScenePage::letterUpdate(float seconds) {
    // 0x440380: the two pieces slide past each other in 0.8 seconds.
    Letter &l = *_letter;
    if (l.t <= 0)
        return;
    l.t = std::max(0.0f, l.t - seconds * 1.25f);
    const int a = l.selected;
    const int b = l.other;
    const float ax = float(kLetterX + kLetterW * (a % 5));
    const float ay = float(kLetterY + kLetterH * (a / 5));
    const float bx = float(kLetterX + kLetterW * (b % 5));
    const float by = float(kLetterY + kLetterH * (b / 5));
    PictureOverride &pa = _overrides[l.pieces[size_t(l.cell[size_t(a)])]];
    PictureOverride &pb = _overrides[l.pieces[size_t(l.cell[size_t(b)])]];
    pa.x = l.t * ax + (1 - l.t) * bx, pa.y = l.t * ay + (1 - l.t) * by;
    pb.x = l.t * bx + (1 - l.t) * ax, pb.y = l.t * by + (1 - l.t) * ay;
    if (l.t == 0) {
        std::swap(l.cell[size_t(a)], l.cell[size_t(b)]);
        char name[24];
        for (const int c : {a, b}) {
            std::snprintf(name, sizeof name, "tornletter_%02d", c + 1);
            _state.tags[name] = l.cell[size_t(c)];
            placeLetterPiece(c);
        }
        l.selected = l.other = -1;
        bool solved = true;
        for (int i = 0; i < Letter::kPieces; i++)
            solved &= l.cell[size_t(i)] == i;
        if (solved) {
            // Its tags go; the bin can't be searched again after
            // "letterregret".
            l.solved = true;
            for (int i = 0; i < Letter::kPieces; i++) {
                std::snprintf(name, sizeof name, "tornletter_%02d", i + 1);
                _state.tags.erase(name);
            }
            _runner->run("tag letterregret, fade in full_letter, talk gen_notebook 1, action hideall");
        }
    }
    draw();
}

void ScenePage::letterAction(const std::string &word) {
    // 0x4404e0: the whole letter read, the pieces put away.
    if (word != "hideall")
        return;
    for (const Ac2Record *o : _letter->pieces)
        if (o)
            _shownNow[o] = false;
    _runner->run("fade out full_letter, fade out, scene hotel.gardeners_01 3 0, fade in");
    draw();
}

// Linda's puzzle box.

void ScenePage::openRingBox() {
    // 0x434e70: each ring turned as its tag was left.
    _rings = std::make_unique<RingBox>();
    RingBox &b = *_rings;
    char name[24];
    for (int k = 0; k < RingBox::kRings; k++) {
        std::snprintf(name, sizeof name, "ring%02d.png", k + 1);
        const Ac2Record *o = objectWithFile(name);
        b.rings[size_t(k)] = o;
        std::snprintf(name, sizeof name, "puzzlering%d", k);
        const auto kept = _state.tags.find(name);
        b.pos[size_t(k)] = kept == _state.tags.end() ? 0 : ((kept->second % 12) + 12) % 12;
        if (!o)
            continue;
        const image::Image &img = picture(o->text("file"));
        PictureOverride p;
        p.x = o->f("x"), p.y = o->f("y");
        p.depth = o->f("depth") != 0 ? o->f("depth") : o->f("z");
        p.cx = float(img.w / 2), p.cy = float(img.h / 2);
        p.roll = float(b.pos[size_t(k)] * 30) * kDegree;
        _overrides[o] = p;
    }
}

int ScenePage::ringAt(int x, int y) const {
    // 0x4394f0: in its picture, turned back by the ring's angle, where it
    // isn't clear; the inner ring first.
    const RingBox &b = *_rings;
    for (int k = 0; k < RingBox::kRings; k++) {
        const Ac2Record *o = b.rings[size_t(k)];
        const auto ov = _overrides.find(o);
        if (!o || ov == _overrides.end() || !objectShown(*o))
            continue;
        const PictureOverride &p = ov->second;
        const float dx = float(x) - (p.x + p.cx);
        const float dy = float(y) - (p.y + p.cy);
        const float c = std::cos(p.roll);
        const float sn = std::sin(p.roll);
        if (hitPicture(o, p.cx + dx * c + dy * sn, p.cy - dx * sn + dy * c, 0, 0))
            return k;
    }
    return -1;
}

void ScenePage::ringClick(int x, int y) {
    // 0x435240: without Miss Porter's index cards, only a grumble; with
    // them, the ring clicked turns a sign, the second and fourth
    // clockwise, the others back.
    RingBox &b = *_rings;
    if (!testCondition("has indexcards", _state)) {
        const char *const grumbles[3] = {"talk gen_puzzle 1", "talk gen_puzzle 5", "talk gen_puzzle 8"};
        _runner->run(grumbles[puzzleRand() % 3]);
        return;
    }
    if (b.turning >= 0 || b.solved)
        return;
    const int k = ringAt(x, y);
    if (k < 0)
        return;
    b.turning = k;
    b.t = 1;
    b.from = float(b.pos[size_t(k)] * 30);
    b.to = b.from + (k % 2 ? 30.0f : -30.0f);
    const char *const sounds[3] = {"slidepuzzle1", "slidepuzzle2", "slidepuzzle3"};
    playSound(sounds[puzzleRand() % 3]);
}

void ScenePage::ringUpdate(float seconds) {
    // 0x435110: half a second a sign; the box tried after each.
    RingBox &b = *_rings;
    if (b.turning < 0)
        return;
    const int k = b.turning;
    b.t = std::max(0.0f, b.t - seconds * 2);
    PictureOverride &p = _overrides[b.rings[size_t(k)]];
    p.roll = (b.t * b.from + (1 - b.t) * b.to) * kDegree;
    if (b.t == 0) {
        int &pos = b.pos[size_t(k)];
        pos = (pos + (k % 2 ? 1 : 11)) % 12;
        p.roll = float(pos * 30) * kDegree;
        char name[24];
        std::snprintf(name, sizeof name, "puzzlering%d", k);
        _state.tags[name] = pos; // kept when it opens too
        b.turning = -1;
        if (b.pos == kRingCode) {
            b.solved = true;
            _runner->run("talk gen_congratulate 2, fade out, movie puzzlebox, scene hotel.linda_01 3 0, "
                         "take bookvoodoo, take keymonk, update, fade in, talk gen_discover 8");
        }
    }
    draw();
}

// For tools: the two put right as a player would.

bool ScenePage::letterStep() {
    // The first cell without its piece, then the cell that has it.
    Letter &l = *_letter;
    if (l.t > 0 || !_runner->idle())
        return true;
    if (l.solved)
        return false;
    auto centre = [&](int cell) {
        pressAt(*this, kLetterX + kLetterW * (cell % 5) + kLetterW / 2,
                kLetterY + kLetterH * (cell / 5) + kLetterH / 2);
        return true;
    };
    for (int i = 0; i < Letter::kPieces; i++) {
        if (l.cell[size_t(i)] == i)
            continue;
        if (l.selected != i)
            return centre(l.selected >= 0 ? l.selected : i);
        for (int c = 0; c < Letter::kPieces; c++)
            if (l.cell[size_t(c)] == i)
                return centre(c);
    }
    return false;
}

int ScenePage::chemistryToTest() const {
    // The first tube filled and not yet tested (chemtestNN 1).
    for (int n = 1; n <= 10; n++) {
        char tag[16];
        std::snprintf(tag, sizeof tag, "chemtest%02d", n);
        const auto it = _state.tags.find(tag);
        if (it != _state.tags.end() && it->second == 1)
            return n;
    }
    return 0;
}

bool ScenePage::chemistryStep() {
    // The book opened, the tube taken, then its chapter.
    const euts::ChemistrySet &c = *_chemistry;
    if (!_runner->idle())
        return true;
    const int tube = c.tube ? c.tube : chemistryToTest();
    if (!tube)
        return false;
    std::string want;
    if (!testCondition("tag chemistfriendopen", _state))
        want = "tag chemistfriendopen";
    else
        want = c.tube ? "action chapter " + std::to_string(kChapters[tube]) : "action tube " + std::to_string(tube);
    return clickRunning(want);
}

bool ScenePage::clickRunning(const std::string &want) {
    // Clicked where the game's pick finds the hotspot whose script holds
    // `want`, or one of whose alternatives runs just it.
    const std::vector<const Ac2Record *> objects = clickableObjects();
    for (size_t i = 0; i < objects.size(); i++) {
        bool match = fs::toLower(objects[i]->text("script")).find(want) != std::string::npos;
        if (const Ac2Value *alternatives = objects[i]->field("listB"))
            for (const auto &[condition, run] : alternatives->pairs)
                match |= fs::toLower(run) == want;
        int x;
        int y;
        if (match && pointFor(i, x, y)) {
            pressAt(*this, x, y);
            return true;
        }
    }
    return false;
}

bool ScenePage::phoneStep() {
    // The code's next digit, once the dial is back at rest.
    const euts::Phone &p = *_phone;
    if (p.turning || !_runner->idle())
        return true;
    if (p.right >= 6)
        return false;
    return clickRunning("action dial " + std::to_string(kPhoneCode[p.right]));
}

bool ScenePage::ringStep() {
    // A ring not yet at its sign, clicked straight above the centre.
    RingBox &b = *_rings;
    if (b.turning >= 0 || !_runner->idle())
        return true;
    if (b.solved || !testCondition("has indexcards", _state))
        return false;
    for (int k = 0; k < RingBox::kRings; k++) {
        if (b.pos[size_t(k)] == kRingCode[size_t(k)])
            continue;
        const Ac2Record *o = b.rings[size_t(k)];
        if (!o)
            return false;
        const PictureOverride &p = _overrides[o];
        const int cx = int(p.x + p.cx);
        for (int y = int(p.y); y < int(p.y + p.cy); y++)
            if (ringAt(cx, y) == k) {
                pressAt(*this, cx, y);
                return true;
            }
        return false;
    }
    return false;
}

// The sea tractor.

void ScenePage::rideSeaTractor() {
    // 0x438310: one of Will's pieces (0x4383c0), then the arrival, its
    // film the first time each way.
    _seaTractor = true;
    if (testCondition("talk 5gnfh02 aaa, !talk com_tractor o", _state))
        _runner->run("talk com_tractor o");
    else if (testCondition("act >2, !talk com_tractor n", _state))
        _runner->run("talk com_tractor n");
    else if (testCondition("act <5", _state))
        _runner->run("shuffle com_tractor a 7");
    else
        _runner->run("shuffle com_tractor i 5");
    const auto dir = _state.tags.find("seatractordir");
    if (dir != _state.tags.end() && dir->second == 1)
        _runner->run("fade out, (!tag seatractor04), movie seatractor04, tag seatractor04, (1), "
                     "scene leather.village_garage 1 0, fade in");
    else
        _runner->run("fade out, (!tag seatractor02), movie seatractor02, tag seatractor02, (1), "
                     "scene ext.landing_landing01 3 0, fade in");
}

} // namespace reluva::awe
