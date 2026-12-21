// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Murder on the Orient Express's puzzle screens (a scene's PUZZ record), run
// by ScenePage's puzzle hooks: the torn letter (0x43ec00), the baggage car's
// safe (0x434390) and the puzzle box (0x433290). Each sees a click before
// the hotspot under it, every left button release, the scene's "action"
// verbs and conditions. See docs/engines/awe/games/motoe/systems/puzzles.md.

#include "engines/awe/attwn/puzzles.h"
#include "engines/awe/euts/puzzles.h"
#include "engines/awe/motoe/puzzles.h"

#include "engines/awe/game/scene_page.h"

#include "common/fs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace reluva::awe {

using motoe::PuzzleBox;
using motoe::Safe;
using motoe::TornLetter;

namespace {

constexpr float kDegree = 0.0174532924f;

// The C library's rand() (MSVC's), as the game shuffles with it.
int msvcRand(unsigned &seed) {
    seed = seed * 214013u + 2531011u;
    return int((seed >> 16) & 0x7fff);
}

bool isPicture(const std::string &file) {
    const std::string f = fs::toLower(file);
    for (const char *e : {".jpg", ".png", ".tga"})
        if (f.size() > 4 && f.compare(f.size() - 4, 4, e) == 0)
            return true;
    return false;
}

// A tag's value, 0 if it isn't set.
int tagOr0(const GameState &state, const std::string &name) {
    const auto it = state.tags.find(name);
    return it == state.tags.end() ? 0 : it->second;
}

// Whether a point is inside a polygon of (x, y) pairs.
bool insidePolygon(const std::vector<std::pair<uint32_t, uint32_t>> &pts, float x, float y) {
    bool inside = false;
    for (size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
        const float xi = float(int32_t(pts[i].first));
        const float yi = float(int32_t(pts[i].second));
        const float xj = float(int32_t(pts[j].first));
        const float yj = float(int32_t(pts[j].second));
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
            inside = !inside;
    }
    return inside;
}

// Torn letter: where pieces snap (0x43f210) and where they're checked
// (0x43f3b0: one more in x).
constexpr int kSnapX[4] = {554, 680, 805, 931};
constexpr int kSnapY[5] = {82, 208, 334, 460, 586};
constexpr int kColEdge[3] = {617, 742, 868};
constexpr int kRowEdge[4] = {145, 271, 397, 523};

// Puzzle box: where its panels are drawn, its pieces' arrows.
constexpr int kBoxX = 89;
constexpr int kBoxY = 130;
const char *const kEndArrows[4] = {"arrowendl", "arrowendr", "arrowendu", "arrowendd"};
const char *const kSideArrows[4] = {nullptr, nullptr, "arrowsideu", "arrowsided"};
const char *const kLidArrows[4] = {"arrowtopf", "arrowtopb", nullptr, nullptr};

} // namespace

bool ScenePage::hitPicture(const Ac2Record *o, float x, float y, int px, int py) const {
    // Inside its picture placed at (px, py), where it isn't transparent
    // (0x437f70).
    if (!o)
        return false;
    const image::Image &img = const_cast<ScenePage *>(this)->picture(o->text("file"));
    const int u = int(std::floor(x)) - px;
    const int v = int(std::floor(y)) - py;
    return img.w > 0 && u >= 0 && v >= 0 && u < img.w && v < img.h && img.pixel(u, v)[3] != 0;
}

void ScenePage::openPuzzle(const std::string &kind) {
    closePuzzle();
    unsigned &seed = _puzzleSeed;
    if (kind == "tornletter") {
        // 0x43ec00: the 20 pieces; their places and turns kept as text tags
        // ("paper01.png" = "x y z turn"); the first time, shuffled among
        // the authored places, each turned 0, 90, 180 or 270 degrees.
        _torn = std::make_unique<TornLetter>();
        TornLetter &t = *_torn;
        struct Place {
            float x, y, z;
            bool used;
        };
        std::vector<Place> places;
        for (int i = 0; i < 20; i++) {
            char name[16];
            std::snprintf(name, sizeof name, "paper%02d.png", i + 1);
            const Ac2Record *o = objectWithFile(name);
            t.pieces.push_back(o);
            places.push_back({o ? o->f("x") : 0, o ? o->f("y") : 0, o ? o->f("z") : 0, false});
            if (o)
                t.topz = std::max(t.topz, o->f("z"));
        }
        for (int i = 0; i < 20; i++) {
            const Ac2Record *o = t.pieces[size_t(i)];
            if (!o)
                continue;
            PictureOverride p;
            const image::Image &img = picture(o->text("file"));
            p.cx = float(img.w / 2), p.cy = float(img.h / 2);
            const std::string key = fs::toLower(fileNameOf(o->text("file")));
            const auto kept = _state.texts.find(key);
            if (kept != _state.texts.end()) {
                std::sscanf(kept->second.c_str(), "%f %f %f %f", &p.x, &p.y, &p.depth, &p.roll);
            } else {
                int r;
                do
                    r = msvcRand(seed) % 20;
                while (places[size_t(r)].used || !t.pieces[size_t(r)]);
                places[size_t(r)].used = true;
                p.x = places[size_t(r)].x, p.y = places[size_t(r)].y, p.depth = places[size_t(r)].z;
                p.roll = float(msvcRand(seed) % 4) * 90 * kDegree;
            }
            _overrides[o] = p;
            if (!_state.tags.count("solved_tornletter"))
                saveTornPiece(i); // solved, the pieces' places are let go, as on solving it
        }
        if (_state.tags.count("solved_tornletter")) {
            // Solved: the whole letter, the pieces gone.
            for (const Ac2Record *o : t.pieces)
                if (o)
                    showObject(objectKeys(*o).back(), false);
            showObject("paperfull", true);
            t.solved = true;
        } else if (const auto top = _state.texts.find("topz"); top != _state.texts.end()) {
            t.topz = float(std::atof(top->second.c_str()));
        }
    } else if (kind == safeRules().kind) {
        // 0x434390: the dial, at 0 every visit (the game reads back tags it
        // never writes). And Then There Were None's two read them back,
        // turned to the number (0x42b020).
        const SafeRules &rules = safeRules();
        _safe = std::make_unique<Safe>();
        Safe &s = *_safe;
        if (rules.kept) {
            s.number = tagOr0(_state, "safecombo_dial");
            s.entered = tagOr0(_state, "safecombo_index");
            s.expected = _state.tags.count("safecombo_dir") ? _state.tags["safecombo_dir"] : 2;
        }
        for (size_t i = 0; i < s.dials.size(); i++) {
            const Ac2Record *dial = rules.dials[i] ? objectWithFile(rules.dials[i]) : nullptr;
            s.dials[i] = dial;
            if (!dial)
                continue;
            PictureOverride p;
            const image::Image &img = picture(dial->text("file"));
            p.x = dial->f("x"), p.y = dial->f("y");
            p.depth = dial->f("depth") != 0 ? dial->f("depth") : dial->f("z");
            p.cx = float(img.w / 2), p.cy = float(img.h / 2);
            p.roll = float(s.number) * -3.6f * kDegree;
            _overrides[dial] = p;
        }
    } else if (kind == "puzzlebox" && _ctx.game && _ctx.game->ringBox) {
        openRingBox(); // Evil Under the Sun's (euts.exe 0x434e70)
    } else if (kind == "puzzlebox") {
        // 0x433290: the box's state from its tags.
        _box = std::make_unique<PuzzleBox>();
        PuzzleBox &b = *_box;
        b.step = tagOr0(_state, "puzzlebox_moveindex");
        b.state[1] = tagOr0(_state, "puzzlebox_endupper");
        b.state[2] = tagOr0(_state, "puzzlebox_endlower");
        b.state[3] = tagOr0(_state, "puzzlebox_side");
        b.state[4] = tagOr0(_state, "puzzlebox_top");
        b.selected = tagOr0(_state, "puzzlebox_arrowpiece");
        b.misses = tagOr0(_state, "puzzlebox_misses");
        b.solved = _boxOpenedHere;
    } else if (kind == "bookcase") {
        _bookcase = true; // And Then There Were None's (0x42db5b)
    } else if (kind == "depositbox") {
        openDepositBox(); // likewise (0x42db90)
    } else if (kind == "finger") {
        openFinger(); // Evil Under the Sun's (euts.exe 0x43808c)
    } else if (kind == "chemistry") {
        _chemistry = std::make_unique<euts::ChemistrySet>(); // likewise (0x438107)
    } else if (kind == "map") {
        openTimeline(); // likewise (0x438171)
    } else if (kind == "phone") {
        openPhone(); // likewise (0x43813c)
    } else if (kind == "seatractor") {
        rideSeaTractor(); // likewise (0x4380cb)
    } else if (kind == "letter") {
        openLetter(); // likewise (0x43fff0)
    }
}

int ScenePage::puzzleRand() {
    return msvcRand(_puzzleSeed);
}

void ScenePage::closePuzzle() {
    _torn.reset();
    _safe.reset();
    _box.reset();
    _bookcase = false;
    _deposit.reset();
    if (_finger)
        stopSound("finger"); // 0x40e289
    _finger.reset();
    _chemistry.reset();
    _timeline.reset();
    _phone.reset();
    _seaTractor = false;
    _letter.reset();
    _rings.reset();
    _overrides.clear();
}

const SafeRules &ScenePage::safeRules() const {
    static const SafeRules kDefault;
    return _ctx.game ? _ctx.game->safe : kDefault;
}

bool ScenePage::puzzleCondition(const std::string &word) const {
    if (_torn)
        // 0x43efc0: the arrows act on a piece picked.
        return !_torn->solved && (word == "left" || word == "right") && _torn->selected >= 0;
    if (_safe)
        // 0x4345f0: "open" once the three numbers are in.
        return word == "open" ? _safe->entered == 3 : true;
    if (_chemistry)
        return chemistryCondition(word);
    if (_timeline)
        return timelineCondition(word);
    if (_phone || _seaTractor || _letter || _rings)
        return false; // euts.exe 0x415bb0
    if (_finger)
        // euts.exe 0x40f240: the magnet can't be taken while the finger
        // turns or points.
        return word != "magnet" || _finger->spin == 0;
    // The bookcase's holds for every word (0x408460); the puzzle box and
    // the deposit boxes have none.
    return _bookcase;
}

bool ScenePage::puzzleDraws(const Ac2Record &o) const {
    // The puzzle box draws the opening lid and the locket itself, after
    // its panels (0x4336b0).
    if (!_box)
        return false;
    const std::string file = fs::toLower(o.text("file"));
    return file.find("topopen") != std::string::npos || file.find("exalocket") != std::string::npos;
}

// The torn letter.

void ScenePage::saveTornPiece(int i) {
    const Ac2Record *o = _torn->pieces[size_t(i)];
    const PictureOverride &p = _overrides[o];
    char buf[96];
    std::snprintf(buf, sizeof buf, "%g %g %g %g", p.x, p.y, p.depth, p.roll);
    _state.texts.renew(fs::toLower(fileNameOf(o->text("file"))), buf);
    std::snprintf(buf, sizeof buf, "%g", _torn->topz);
    _state.texts.renew("topz", buf);
}

void ScenePage::snapTornPiece(int i) {
    // 0x43f210: dropped inside the frame, to the nearest cell; else kept
    // on the screen.
    PictureOverride &p = _overrides[_torn->pieces[size_t(i)]];
    const int cx = int(p.x + p.cx);
    const int cy = int(p.y + p.cy);
    if (cx >= 491 && cx < 992 && cy >= 18 && cy < 648) {
        int col = 0;
        int row = 0;
        for (int e : kColEdge)
            col += cx > e;
        for (int e : kRowEdge)
            row += cy > e;
        p.x = float(kSnapX[col]) - p.cx;
        p.y = float(kSnapY[row]) - p.cy;
        return;
    }
    if (cx < 0)
        p.x -= float(cx);
    if (cx > 1024)
        p.x -= float(cx - 1024);
    if (cy < 0)
        p.y -= float(cy);
    if (cy > 700)
        p.y -= float(cy - 700);
}

bool ScenePage::checkTornLetter() {
    // 0x43f3b0: each piece within 5 pixels of its cell (one right of where
    // they snap) and within 15 degrees of upright.
    TornLetter &t = *_torn;
    for (int i = 0; i < 20; i++) {
        const Ac2Record *o = t.pieces[size_t(i)];
        if (!o)
            return false;
        const PictureOverride &p = _overrides[o];
        if (std::abs(int(p.x + p.cx) - (kSnapX[i % 4] + 1)) > 5 || std::abs(int(p.y + p.cy) - kSnapY[i / 4]) > 5)
            return false;
        int a = int(int16_t(int(p.roll * 57.2957764f))) % 360;
        if (a < 0)
            a += 360;
        if (a > 15 && a < 345)
            return false;
    }
    t.solved = true;
    if (t.selected >= 0)
        _overrides[t.pieces[size_t(t.selected)]].colour = {1, 1, 1, 1};
    t.selected = -1;
    _runner->run("fade in paperfull, tag solved_tornletter, talk gen_tornpaper 2");
    for (const Ac2Record *o : t.pieces)
        _state.texts.erase(fs::toLower(fileNameOf(o->text("file"))));
    _state.texts.erase("topz");
    return true;
}

// The safe.

void ScenePage::turnDial(int direction) {
    // A number a step (3.6 degrees): right counts down, left up.
    Safe &s = *_safe;
    for (const Ac2Record *dial : s.dials)
        if (dial)
            _overrides[dial].roll += (direction == 1 ? 3.6f : -3.6f) * kDegree;
    s.number += direction == 1 ? -1 : 1;
    s.number = (s.number + 100) % 100;
    playSound("1safeclick");
}

void ScenePage::writeSafeTags() {
    // Written but never read back (0x434750); kept for saved games.
    _state.tags["safecombo_dial"] = _safe->number;
    _state.tags["safecombo_index"] = _safe->entered;
    _state.tags["safecombo_dir"] = _safe->expected;
}

// The puzzle box.

std::string ScenePage::boxEndPicture() const {
    // 0x433f80: the near end as its two halves stand.
    const int u = _box->state[1];
    const int l = _box->state[2];
    if (u == 4 || l == 4)
        return "endtlbrdown.png";
    static const struct {
        int u;
        int l;
        const char *file;
    } kEnds[] = {{0, 0, "end.png"},   {1, 0, "endtl.png"}, {0, 2, "endbr.png"},  {1, 2, "endtlbr.png"},
                 {2, 0, "endtr.png"}, {0, 1, "endbl.png"}, {2, 1, "endtrbl.png"}};
    for (const auto &e : kEnds)
        if (e.u == u && e.l == l)
            return e.file;
    return {};
}

std::string ScenePage::boxSidePicture() const {
    const int s = _box->state[3];
    return s == 0 ? "side.png" : s == 3 ? "sideup01.png" : s == 7 ? "sideup02.png" : std::string();
}

int ScenePage::boxArrowAt(int x, int y) const {
    // The selected piece's first arrow under the point (0x433ba0); the end
    // arrows moved up for the upper half, down for the lower.
    const int p = _box->selected;
    const char *const *names = p == 1 || p == 2 ? kEndArrows : p == 3 ? kSideArrows : p == 4 ? kLidArrows : nullptr;
    if (!names)
        return 0;
    for (int a = 0; a < 4; a++) {
        if (!names[a])
            continue;
        const Ac2Record *o = objectWithFile(std::string(names[a]) + ".png");
        if (!o)
            continue;
        const int dy = p == 1 ? -50 : p == 2 ? 50 : 0;
        if (hitPicture(o, float(x), float(y), int(o->f("x")), int(o->f("y")) + dy))
            return a + 1;
    }
    return 0;
}

bool ScenePage::boxMovePossible(int piece, int arrow) const {
    // 0x4338e0: an end half can't slide further the way it has gone.
    if (piece >= 3)
        return true;
    const int s = _box->state[piece];
    return !(s == 1 && arrow == 1) && !(s == 2 && arrow == 2);
}

bool ScenePage::boxMoveCorrect(int piece, int arrow) const {
    // 0x433950: the solution, step by step (pairs either way round).
    const PuzzleBox &b = *_box;
    const int u = b.state[1];
    const int l = b.state[2];
    switch (b.step) {
    case 0:
    case 1:
        return (piece == 1 && arrow == 2 && u == 0) || (piece == 2 && arrow == 1 && l == 0);
    case 2:
    case 5:
        return piece == 3 && arrow == 3;
    case 3:
    case 4:
        return (piece == 1 && arrow == 1 && u == 2) || (piece == 2 && arrow == 2 && l == 1);
    case 6:
    case 7:
        return (piece == 1 && arrow == 1 && u == 0) || (piece == 2 && arrow == 2 && l == 0);
    case 8:
        return (piece == 1 || piece == 2) && arrow == 4;
    case 9:
        return piece == 4 && arrow == 1;
    default:
        return false;
    }
}

void ScenePage::writeBoxTags() {
    const PuzzleBox &b = *_box;
    _state.tags["puzzlebox_moveindex"] = b.step;
    _state.tags["puzzlebox_endupper"] = b.state[1];
    _state.tags["puzzlebox_endlower"] = b.state[2];
    _state.tags["puzzlebox_side"] = b.state[3];
    _state.tags["puzzlebox_top"] = b.state[4];
    _state.tags["puzzlebox_arrowpiece"] = b.selected;
    _state.tags["puzzlebox_misses"] = b.misses;
}

void ScenePage::drawPuzzleBox() {
    // 0x4336b0, after the scene: the lid, the side, the end, each with the
    // picked piece's arrows (and the one under the mouse lit if it may
    // move); solved, the opening lid with the side over it, then the
    // locket.
    const PuzzleBox &b = *_box;
    auto at = [&](const std::string &file, int x, int y) {
        if (const Ac2Record *o = objectWithFile(file))
            image::blitOver(_ctx.screen, picture(o->text("file")), x, y);
    };
    auto arrows = [&](int piece, const char *const *names) {
        if (b.selected != piece)
            return;
        const int dy = piece == 1 ? -50 : piece == 2 ? 50 : 0;
        const int over = boxArrowAt(_lastMouseX, _lastMouseY);
        for (int a = 0; a < 4; a++) {
            if (!names[a])
                continue;
            const Ac2Record *o = objectWithFile(std::string(names[a]) + ".png");
            if (!o)
                continue;
            const int x = int(o->f("x"));
            const int y = int(o->f("y")) + dy;
            image::blitOver(_ctx.screen, picture(o->text("file")), x, y);
            if (over == a + 1 && boxMovePossible(piece, a + 1))
                at(std::string(names[a]) + "o.png", x, y);
        }
    };
    if (!b.solved) {
        if (b.state[4] == 0)
            at("top.png", kBoxX, kBoxY);
        arrows(4, kLidArrows);
    }
    at(boxSidePicture(), kBoxX, kBoxY);
    arrows(3, kSideArrows);
    at(boxEndPicture(), kBoxX, kBoxY);
    arrows(b.selected == 2 ? 2 : 1, kEndArrows);
    if (!b.solved)
        return;
    // The lid opening, the side in front of it within (440, 0) 583 x 436.
    for (const Ac2Record *o : _scene.objects()) {
        const std::string file = fs::toLower(o->text("file"));
        if (file.find("topopen") == std::string::npos || !objectShown(*o))
            continue;
        if (const auto loop = _loops.find(o); loop != _loops.end() && loop->second.frame.w)
            image::blitOver(_ctx.screen, loop->second.frame, int(o->f("x")), int(o->f("y")));
        if (const Ac2Record *side = objectWithFile(boxSidePicture())) {
            const image::Image &img = picture(side->text("file"));
            image::Image clip;
            clip.w = 583, clip.h = 436;
            clip.rgba.assign(size_t(clip.w) * clip.h * 4, 0);
            for (int y = 0; y < clip.h; y++)
                for (int x = 0; x < clip.w; x++) {
                    const int u = 440 + x - kBoxX;
                    const int v = y - kBoxY;
                    if (u >= 0 && v >= 0 && u < img.w && v < img.h)
                        std::copy_n(img.pixel(u, v), 4, clip.pixel(x, y));
                }
            image::blitOver(_ctx.screen, clip, 440, 0);
        }
    }
    for (const Ac2Record *o : _scene.objects())
        if (fs::toLower(o->text("file")).find("exalocket") != std::string::npos && objectShown(*o))
            image::blitOver(_ctx.screen, picture(o->text("file")), int(o->f("x")), int(o->f("y")));
}

// Input.

void ScenePage::puzzleClick(int x, int y) {
    if (_letter) {
        letterClick(x, y);
        return;
    }
    if (_rings) {
        ringClick(x, y);
        return;
    }
    if (_finger) {
        fingerClick(x, y);
        return;
    }
    if (_timeline) {
        timelineClick(x, y);
        return;
    }
    if (_deposit) {
        depositClick(x, y);
        return;
    }
    if (_torn && !_torn->solved) {
        // 0x43ed00: the front-most picture with something under the point,
        // a hotspot first; a piece is picked up (tinted, brought forward).
        TornLetter &t = *_torn;
        if (hotspotAt(x, y))
            return;
        const Ac2Record *best = tornPick(x, y);
        if (!best || fs::toLower(best->text("file")).find("paper") == std::string::npos)
            return;
        const auto it = std::find(t.pieces.begin(), t.pieces.end(), best);
        if (it == t.pieces.end())
            return;
        if (t.selected >= 0)
            _overrides[t.pieces[size_t(t.selected)]].colour = {1, 1, 1, 1};
        t.selected = int(it - t.pieces.begin());
        PictureOverride &p = _overrides[best];
        p.colour = {1, 1, 0.75f, 1};
        t.dragging = true;
        if (p.depth < t.topz)
            p.depth = ++t.topz;
        playSound("mouseover2");
        t.dragX = x, t.dragY = y;
        draw();
        return;
    }
    if (_box && !_box->solved) {
        // 0x4337b0.
        PuzzleBox &b = *_box;
        if (b.selected == 0) {
            b.selected = boxPieceAt(x, y);
            writeBoxTags();
            draw();
            return;
        }
        const int piece = b.selected;
        const int arrow = boxArrowAt(x, y);
        if (arrow == 0) {
            b.selected = 0;
        } else if (!boxMovePossible(piece, arrow)) {
            return;
        } else if (boxMoveCorrect(piece, arrow)) {
            playSound("slidepuzzle" + std::to_string(msvcRand(_puzzleSeed) % 3 + 1));
            if (b.step == 9 && piece == 4 && arrow == 1) {
                // Open (3.7), and the box's tags removed (0x43407d..0x4340e2),
                // none written after: entered again, or a save made here
                // loaded, it's a box from the start, not one a move from
                // giving the locket again.
                b.solved = _boxOpenedHere = true;
                playSound("puzzlelid");
                _runner->run("show topopen, wait 1.9, hide topopen, talk gen_puzzle 6, tag puzzlebox_solved, fade in "
                             "exalocket, talk gen_takeobject 1, fade out exalocket, take locket");
                for (const char *tag : {"puzzlebox_endupper", "puzzlebox_endlower", "puzzlebox_side", "puzzlebox_top",
                                        "puzzlebox_moveindex", "puzzlebox_arrowpiece", "puzzlebox_misses"})
                    _state.tags.erase(tag);
                draw();
                return;
            } else {
                int &s = b.state[piece];
                if (s == 1 && arrow == 2)
                    s = 0;
                else if (s == 2 && arrow == 1)
                    s = 0;
                else if (s == 3 && arrow == 3)
                    s = 7;
                else
                    s = arrow;
                b.step++;
                b.misses = 0;
            }
            b.selected = 0;
        } else {
            // A wrong move: the third in a row starts again.
            if (b.misses == 2) {
                b = PuzzleBox();
                _runner->run("talk gen_puzzle 3");
            } else {
                b.misses++;
                _runner->run("talk gen_puzzle 4");
            }
            b.selected = 0;
        }
        writeBoxTags();
        draw();
    }
}

const Ac2Record *ScenePage::tornPick(int x, int y) const {
    // 0x43ed00: the front-most picture with something under the point.
    const Ac2Record *best = nullptr;
    float bestDepth = -1e9f;
    for (const Ac2Record *o : _scene.objects()) {
        if (!objectShown(*o) || !isPicture(o->text("file")))
            continue;
        const image::Image &img = const_cast<ScenePage *>(this)->picture(o->text("file"));
        if (img.w <= 0)
            continue;
        float d;
        float ox = o->f("x");
        float oy = o->f("y");
        float roll = 0;
        float cx = 0;
        float cy = 0;
        if (const auto ov = _overrides.find(o); ov != _overrides.end()) {
            d = ov->second.depth, ox = ov->second.x, oy = ov->second.y;
            roll = ov->second.roll, cx = ov->second.cx, cy = ov->second.cy;
        } else {
            d = o->f("depth") != 0 ? o->f("depth") : o->f("z");
        }
        if (d <= bestDepth)
            continue;
        // The unrotated box, then the pixel turned back about the centre.
        const float px = float(x);
        const float py = float(y);
        if (px < ox || py < oy || px >= ox + float(img.w) || py >= oy + float(img.h))
            continue;
        if (o->i("alpha") != 0) {
            const float dx = px - (ox + cx);
            const float dy = py - (oy + cy);
            const float c = std::cos(roll);
            const float s = std::sin(roll);
            const int u = int(std::floor(dx * c + dy * s + cx));
            const int v = int(std::floor(-dx * s + dy * c + cy));
            if (u < 0 || v < 0 || u >= img.w || v >= img.h || img.pixel(u, v)[3] == 0)
                continue;
        }
        best = o, bestDepth = d;
    }
    return best;
}

int ScenePage::boxPieceAt(int x, int y) const {
    // A piece of the box (0x4337b0): the end (its upper half inside the
    // "endtop" outline), the side, the lid; 0 none.
    if (hitPicture(objectWithFile(boxEndPicture()), float(x), float(y), kBoxX, kBoxY)) {
        for (const Ac2Record *o : _scene.objects())
            if (o->tag == "SPOT" && fs::toLower(o->text("name")) == "endtop")
                if (const Ac2Value *poly = o->field("listD");
                    poly && poly->numbers.size() >= 3 && insidePolygon(poly->numbers, float(x), float(y)))
                    return 1;
        return 2;
    }
    if (hitPicture(objectWithFile(boxSidePicture()), float(x), float(y), kBoxX, kBoxY))
        return 3;
    if (hitPicture(objectWithFile("top.png"), float(x), float(y), kBoxX, kBoxY))
        return 4;
    return 0;
}

void ScenePage::puzzleRelease(int x, int y) {
    if (_finger) {
        fingerRelease(x, y);
        return;
    }
    if (_torn && _torn->selected >= 0 && _torn->dragging) {
        // 0x43ee40: dropped, snapped, kept, checked.
        _torn->dragging = false;
        snapTornPiece(_torn->selected);
        saveTornPiece(_torn->selected);
        playSound("mouseover2");
        checkTornLetter();
        draw();
    }
    if (_safe) {
        // 0x434620: a number counts if the dial was turned the way expected
        // and stopped on it.
        Safe &s = *_safe;
        const SafeRules &rules = safeRules();
        if (s.spinning == s.expected && s.entered < 3 && s.number == rules.combination[size_t(s.entered)]) {
            s.entered++;
            if (s.entered == 3) {
                _runner->run(rules.opened);
                s.spinning = 0;
                writeSafeTags();
                return;
            }
            s.expected = s.expected == 2 ? 1 : 2;
        }
        s.spinning = 0;
        writeSafeTags();
    }
}

void ScenePage::puzzleUpdate(float seconds) {
    if (_finger)
        fingerUpdate(seconds);
    if (_timeline)
        timelineUpdate(seconds);
    if (_phone)
        phoneUpdate();
    if (_letter)
        letterUpdate(seconds);
    if (_rings)
        ringUpdate(seconds);
    if (_deposit) {
        depositUpdate(seconds);
        placeDepositLetters(); // as the drawers stand, whatever "update" made of their conditions
    }
    if (_torn && _torn->dragging && _torn->selected >= 0) {
        // The piece follows the mouse (0x43ecc0).
        PictureOverride &p = _overrides[_torn->pieces[size_t(_torn->selected)]];
        if (_lastMouseX != _torn->dragX || _lastMouseY != _torn->dragY) {
            p.x += float(_lastMouseX - _torn->dragX);
            p.y += float(_lastMouseY - _torn->dragY);
            _torn->dragX = _lastMouseX, _torn->dragY = _lastMouseY;
            draw();
        }
    }
    if (_safe && _safe->spinning > 0) {
        // Held: on after a quarter second, faster each step, to about 30
        // numbers a second (0x434690).
        Safe &s = *_safe;
        s.timer += seconds;
        while (s.timer >= s.interval) {
            s.timer -= s.interval;
            turnDial(s.spinning);
            if (s.interval > 0.035f)
                s.interval *= 0.75f;
        }
        draw();
    }
}

void ScenePage::puzzleAction(const std::string &word, const std::string &arg) {
    if (_bookcase) {
        bookcaseAction(word, arg);
        return;
    }
    if (_finger) {
        fingerAction(word);
        return;
    }
    if (_chemistry) {
        chemistryAction(word, arg);
        return;
    }
    if (_timeline) {
        timelineAction(word);
        return;
    }
    if (_phone) {
        phoneAction(word, arg);
        return;
    }
    if (_letter) {
        letterAction(word);
        return;
    }
    if (_torn && _torn->selected >= 0) {
        // 0x43eeb0: the picked piece turned a quarter, about its centre.
        PictureOverride &p = _overrides[_torn->pieces[size_t(_torn->selected)]];
        float deg = p.roll / kDegree + (word == "left" ? 90.0f : -90.0f);
        if (deg >= 360)
            deg -= 360;
        if (deg < 0)
            deg += 360;
        p.roll = deg * kDegree;
        saveTornPiece(_torn->selected);
        playSound(msvcRand(_puzzleSeed) & 1 ? "paperpuzzle1" : "paperpuzzle2");
        checkTornLetter();
        draw();
        return;
    }
    if (_safe && _safe->dials[0]) {
        // 0x434500: right counts down, left up; turning the other way once
        // a number is in starts again.
        Safe &s = *_safe;
        const int dir = word == "right" ? 1 : 2;
        s.spinning = dir;
        turnDial(dir);
        if ((s.spinning != s.expected || s.entered == 3) && s.entered > 0) {
            // Started again: Orient Express's dial back to 0; And Then
            // There Were None's stays where it is (0x42b2a0).
            _runner->run(safeRules().again);
            s.spinning = 0, s.entered = 0, s.expected = 2;
            if (!safeRules().kept) {
                s.number = 0;
                _overrides[s.dials[0]].roll = 0;
            }
        }
        s.timer = 0, s.interval = 0.25f;
        writeSafeTags();
        draw();
    }
}

// For tools: the puzzle solved as a player would.

std::string ScenePage::puzzleOpen() const {
    // (Not the bookcase: its shelves are hotspots, its books items.)
    return _torn            ? "tornletter"
           : _safe          ? safeRules().kind
           : _box || _rings ? "puzzlebox"
           : _deposit       ? "depositbox"
           : _letter        ? "letter"
           : _chemistry     ? "chemistry"
           : _phone         ? "phone"
                            : "";
}

bool ScenePage::puzzleSolved() const {
    return (_torn && _torn->solved) || (_safe && _state.tags.count(safeRules().solved)) ||
           (_deposit && _state.tags.count("depositboxsolved")) || (_box && _box->solved) ||
           (_letter && _letter->solved) || (_rings && _rings->solved) ||
           (_chemistry && !_chemistry->tube && !chemistryToTest()) ||
           (_phone && _phone->right == 6 && !_phone->turning);
}

bool ScenePage::puzzleStep() {
    // The mouse pressed and let go where the puzzle's own checks say: a
    // point on what's to be picked, with no hotspot over it.
    auto mouse = [&](EventType type, int x, int y) {
        Event ev;
        ev.type = type;
        ev.mouseX = x, ev.mouseY = y;
        ev.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        ev.clicks = type == EventType::kMouseDown ? 1 : 0;
        handleEvent(ev);
    };
    auto free = [&](int x, int y) {
        const Ac2Record *o = pickAllowed(x, y) ? pickAt(x, y) : nullptr;
        return !hotspotAt(x, y) && !(o && clickable(*o));
    };
    // The first point (every 3 pixels) that passes `test`.
    auto find = [&](const std::function<bool(int, int)> &test, int &fx, int &fy) {
        for (int y = 1; y < kScreenH; y += 3)
            for (int x = 1; x < kScreenW; x += 3)
                if (test(x, y) && free(x, y)) {
                    fx = x, fy = y;
                    return true;
                }
        return false;
    };
    // A hotspot's script run, as its click runs it (the letter's and the
    // safe's arrows: "action left").
    auto arrow = [&](const std::string &word) {
        for (const Ac2Record *o : _scene.objects()) {
            if (o->tag != "SPOT" || !objectShown(*o))
                continue;
            bool match = fs::toLower(o->text("script")) == "action " + word;
            if (const Ac2Value *alternatives = o->field("listB"))
                for (const auto &[condition, run] : alternatives->pairs)
                    match |= fs::toLower(run) == "action " + word;
            if (match) {
                runScript(*o);
                _runner->update(0);
                return true;
            }
        }
        return false;
    };
    int x = 0;
    int y = 0;
    if (_deposit)
        return depositStep();
    if (_letter)
        return letterStep();
    if (_rings)
        return ringStep();
    if (_chemistry)
        return chemistryStep();
    if (_phone)
        return phoneStep();
    if (_box) {
        // The move the solution asks for next.
        PuzzleBox &b = *_box;
        if (b.solved || !_runner->idle())
            return false;
        int piece = 0;
        int dir = 0;
        for (int p = 1; p <= 4 && !piece; p++)
            for (int a = 1; a <= 4 && !piece; a++)
                if (boxMovePossible(p, a) && boxMoveCorrect(p, a))
                    piece = p, dir = a;
        if (!piece)
            return false;
        if (b.selected != piece) {
            // Picked (another one dropped first, by a click off its arrows).
            if (!find([&](int px, int py) { return boxPieceAt(px, py) == piece && boxArrowAt(px, py) == 0; }, x, y))
                return false;
        } else if (!find([&](int px, int py) { return boxArrowAt(px, py) == dir; }, x, y)) {
            return false;
        }
        mouse(EventType::kMouseDown, x, y);
        mouse(EventType::kMouseUp, x, y);
        return true;
    }
    if (_torn) {
        // A piece not yet in its cell upright, one that shows (the one
        // picked first): picked, turned upright, dragged to its cell.
        TornLetter &t = *_torn;
        if (t.solved || !_runner->idle())
            return false;
        auto done = [&](int i) {
            const PictureOverride &p = _overrides[t.pieces[size_t(i)]];
            int a = int(int16_t(int(p.roll * 57.2957764f))) % 360;
            if (a < 0)
                a += 360;
            return std::abs(int(p.x + p.cx) - (kSnapX[i % 4] + 1)) <= 5 &&
                   std::abs(int(p.y + p.cy) - kSnapY[i / 4]) <= 5 && (a <= 15 || a >= 345);
        };
        std::vector<int> order;
        if (t.selected >= 0)
            order.push_back(t.selected);
        for (int i = 0; i < int(t.pieces.size()); i++)
            if (i != t.selected)
                order.push_back(i);
        for (const int i : order) {
            const Ac2Record *o = t.pieces[size_t(i)];
            if (!o)
                return false;
            if (done(i) || !find([&](int px, int py) { return tornPick(px, py) == o; }, x, y))
                continue;
            const PictureOverride p = _overrides[o];
            int a = int(int16_t(int(p.roll * 57.2957764f))) % 360;
            if (a < 0)
                a += 360;
            if (t.selected != i) {
                mouse(EventType::kMouseDown, x, y);
                mouse(EventType::kMouseUp, x, y);
                return true;
            }
            if (a > 15 && a < 345)
                return arrow("left");
            const int dx = kSnapX[i % 4] + 1 - int(p.x + p.cx);
            const int dy = kSnapY[i / 4] - int(p.y + p.cy);
            mouse(EventType::kMouseDown, x, y);
            mouse(EventType::kMouseMove, x + dx, y + dy);
            puzzleUpdate(0);
            mouse(EventType::kMouseUp, x + dx, y + dy);
            return true;
        }
        return false;
    }
    if (_safe) {
        // 6 left, a turn right back to 6, a turn left back to 6: a press
        // and a let go a number.
        Safe &s = *_safe;
        if (!_runner->idle() || _state.tags.count(safeRules().solved))
            return false;
        if (s.entered == 3) {
            // Then the handle: the hotspot that "action open" lets open.
            if (s.opening)
                return false;
            for (const Ac2Record *o : _scene.objects())
                if (const Ac2Value *alternatives = o->field("listB");
                    o->tag == "SPOT" && alternatives && objectShown(*o))
                    for (const auto &[condition, run] : alternatives->pairs)
                        if (fs::toLower(condition).find("action open") != std::string::npos &&
                            testCondition(condition, _state)) {
                            s.opening = true;
                            runScript(*o);
                            return true;
                        }
            return false;
        }
        if (!arrow(s.expected == 2 ? "left" : "right"))
            return false;
        mouse(EventType::kMouseUp, _lastMouseX, _lastMouseY);
        return true;
    }
    return false;
}

} // namespace reluva::awe
