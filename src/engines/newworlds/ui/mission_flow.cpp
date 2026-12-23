// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/ui/mission_surface.h"
#include "engines/newworlds/pages/viewers.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace reluva::newworlds {

namespace {

// MISSION REPORT: in the screen's right half, kReportMargin in from its
// sides, at most kReportW wide and at least kReportRight from the screen's
// edge; a line and kReportFoot more under its lines.
constexpr int kReportW = 300;
constexpr int kReportMargin = 10;
constexpr int kReportRight = 8;
constexpr int kReportFoot = 16;
// CONTINUE: its label kContinuePadX and kContinuePadY in from the edges, the
// button kContinueRight and kContinueFoot in from the screen's corner.
constexpr int kContinuePadX = 8;
constexpr int kContinuePadY = 4;
constexpr int kContinueRight = 16;
constexpr int kContinueFoot = 12;

} // namespace

void MissionViewer::startFlow() {
    stopBriefing();
    stopPlay();
    _flow = Flow::kLoading;
    _flowStartMs = kFlowUnstarted; // (timed from the next update: the clock may be stale)
    _dirty = true;
}

void MissionViewer::endFlow() {
    const Flow was = _flow;
    _flow = Flow::kNone;
    if (was == Flow::kReport && _flowWon && isCampaignFinale(_missions[size_t(_current)].shortName))
        _campaignWon = side();
    if (was == Flow::kBriefing)
        stopBriefing();
    stopPlay();
    _dirty = true;
    redraw();
    updateTitle();
}

void MissionViewer::setProgressFile(const std::filesystem::path &gameIni) {
    _progressFile = gameIni;
    _progress = CampaignProgress{};
    std::ifstream in(gameIni, std::ios::binary);
    if (!in)
        return;
    std::stringstream text;
    text << in.rdbuf();
    _progress = parseProgress(text.str());
}

// STNW.exe does this as a won mission goes on (0x4ded6c): the next level's
// number (its flow table's, for the side played) is written to game.ini if
// it is further than the side has been.
void MissionViewer::recordWin() {
    if (_progressFile.empty() || _missions.empty())
        return;
    const char race = side();
    const int alignment = sideAlignment(race);
    const int number = levelNumber(_missions, nextLevel(_missions[size_t(_current)].shortName, race));
    if (alignment < 0 || number == 0 || number <= _progress.reached[size_t(alignment)])
        return;
    std::string text;
    if (std::ifstream in(_progressFile, std::ios::binary); in) {
        std::stringstream s;
        s << in.rdbuf();
        text = s.str();
    }
    const std::string updated = recordProgress(text, alignment, number);
    std::ofstream out(_progressFile, std::ios::binary | std::ios::trunc);
    if (out << updated) {
        _progress = parseProgress(updated);
        _progress.reached[size_t(alignment)] = std::max(_progress.reached[size_t(alignment)], number);
    }
}

void MissionViewer::continueFlow() {
    const std::string here = _missions[size_t(_current)].shortName;
    const char race = side();
    const std::string next = _flowWon ? nextLevel(here, race) : here;
    endFlow();
    if (next.empty())
        return;
    auto same = [](std::string_view a, std::string_view b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                   return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
               });
    };
    const auto it =
        std::find_if(_missions.begin(), _missions.end(), [&](const Level &l) { return same(l.shortName, next); });
    if (it == _missions.end())
        return;
    const int index = int(it - _missions.begin());
    if (index != _current)
        show(index);
    const std::vector<char> sides = missionSides(next);
    const auto at = std::find(sides.begin(), sides.end(), race);
    if (at != sides.end() && int(at - sides.begin()) != _side) {
        _side = int(at - sides.begin());
        loadSide();
    }
    startFlow();
}

bool MissionViewer::startRun(std::string_view shortName, char race, bool cadet) {
    const auto it = std::find_if(_missions.begin(), _missions.end(), [&](const Level &l) {
        return l.shortName.size() == shortName.size() &&
               std::equal(l.shortName.begin(), l.shortName.end(), shortName.begin(), [](char x, char y) {
                   return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
               });
    });
    if (it == _missions.end())
        return false;
    endFlow();
    _shown = true;
    show(int(it - _missions.begin()));
    const std::vector<char> sides = missionSides(it->shortName);
    const auto at = std::find(sides.begin(), sides.end(), race);
    if (at != sides.end() && int(at - sides.begin()) != _side) {
        _side = int(at - sides.begin());
        loadSide();
    }
    setCadetMode(cadet);
    startFlow();
    return true;
}

// A button as CONTINUE is drawn: its label in a framed box, its right
// edge at right.
MissionViewer::Rect MissionViewer::drawButton(const std::string &label, int right, int top) {
    const int bw = _ui.smallWidth(label) + 2 * kContinuePadX;
    const int bh = _ui.smallHeight() + 2 * kContinuePadY;
    const Rect r{right - bw, top, bw, bh};
    fillRect(_screen, r.x, r.y, bw, bh, Color{10, 20, 40});
    frameRect(_screen, r.x, r.y, bw, bh, _ui.textColor());
    _ui.drawSmall(_screen, r.x + kContinuePadX, r.y + kContinuePadY, label, _ui.brightColor());
    return r;
}

// The game's briefing buttons (STNW.exe's briefing loop: "Mission", "Begin
// Mission"; "Next", "Skip to Next Scene", gone on the last scene): the
// race's long pills, bottom right, as the recordings of J6's briefings at
// 1024 x 768 show them (NEXT at 761, 741 and MISSION at 874, 741, each
// about 60 x 13): placed from the 640 x 480 layout (476 and 546, 463),
// drawn at their own size, as the briefing's boxes are.
void MissionViewer::drawBriefingButtons() {
    constexpr int kPillW = 60;
    constexpr int kPillH = 13;
    if (_uiSide != side()) {
        _uiSide = side();
        _ui = GameUi{};
        _ui.load(_archives, _uiSide);
    }
    auto pill = [&](const char *label, int x640) {
        const Rect r{x640 * _screen.w / 640, 463 * _screen.h / 480, kPillW, kPillH};
        if (_ui.loaded())
            _ui.drawPill(_screen, r.x, r.y, r.w, r.h, label, true);
        else
            drawButton(label, r.x + r.w, r.y);
        return r;
    };
    _missionButton = pill("MISSION", 546);
    _nextButton = {};
    if (!onLastStep())
        _nextButton = pill("NEXT", 476);
}

// The loading boxes' heading: the mission as the game labels it
// ("FEDERATION LEVEL 01", "JOINT LEVEL 03", the tutorials, the bonus
// missions).
std::string MissionViewer::levelLabel() const {
    const std::string &m = _missions[size_t(_current)].shortName;
    const int n = std::atoi(m.c_str() + 1);
    auto two = [](int v) { return (v < 10 ? "0" : "") + std::to_string(v); };
    switch (m.empty() ? ' ' : m[0]) {
    case 'F':
        return "FEDERATION LEVEL " + two(n);
    case 'K':
        return "KLINGON LEVEL " + two(n);
    case 'R':
        return "ROMULAN LEVEL " + two(n);
    case 'J':
        return "JOINT LEVEL " + two(n);
    case 'C':
        if (n >= 9 && n <= 11)
            return std::string("BONUS ") + (n == 9 ? "FEDERATION" : n == 10 ? "KLINGON" : "ROMULAN") + " MISSION";
        return "TUTORIAL";
    default:
        return _missions[size_t(_current)].title;
    }
}

// The run's screens: the loading boxes over the three emblems (with the
// mission's label, what's being readied and how far it has got), and the
// debriefing: the race's emblem, then the side's won or lost screen with
// the MISSION REPORT (each objective complete or not) and CONTINUE.
void MissionViewer::drawFlow() {
    const Level &level = _missions[size_t(_current)];
    const char side = this->side();
    if (_uiSide != side) {
        _uiSide = side;
        _ui = GameUi{};
        _ui.load(_archives, side);
    }
    fillScreen(_screen, Color{});
    auto blit = [&](const Texture &t, int x0, int y0, int w, int h) {
        for (int y = 0; y < h; ++y) {
            if (y0 + y < 0 || y0 + y >= _screen.h)
                continue;
            uint8_t *row = _screen.row(y0 + y);
            const int sy = y * t.height / h;
            for (int x = 0; x < w; ++x) {
                if (x0 + x < 0 || x0 + x >= _screen.w)
                    continue;
                const uint8_t *p = &t.rgba[(size_t(sy) * size_t(t.width) + size_t(x * t.width / w)) * 4];
                uint8_t *o = row + (x0 + x) * 4;
                o[0] = p[0], o[1] = p[1], o[2] = p[2];
            }
        }
    };
    if (!_ui.loaded()) {
        drawText(kPanelMargin, kPanelMargin, "no GUI archive for this side", kNoteColor);
        return;
    }
    const int lh = _ui.smallHeight();
    if (_flow == Flow::kReport) {
        // Won: the race's emblem (the game never shows its f_win tiles);
        // lost: the lose tiles (exe.md#the-selection-panel).
        if (auto it = _losses.find(side); !_flowWon && it != _losses.end())
            blit(it->second, 0, 0, _screen.w, _screen.h);
        else if (auto e = _emblems.find(side); e != _emblems.end())
            blit(e->second, 0, 0, _screen.w, _screen.h);
        // MISSION REPORT, right of centre, under the MISSION LOG heading:
        // won, each objective listed, complete or incomplete; lost, only the
        // fail criterion that fired.
        std::vector<std::pair<std::string, Color>> lines;
        lines.push_back({"MISSION LOG", _ui.brightColor()});
        const int w = std::min(kReportW, _screen.w / 2 - 2 * kReportMargin);
        if (!_flowWon && _run && _run->failedCriterion()) {
            const std::string *t = _table.find(_run->failedCriterion());
            for (const std::string &l :
                 _ui.wrapSmall((t ? *t : std::to_string(_run->failedCriterion())) + " - FAILED", w - 2 * kPanelInset))
                lines.push_back({l, _ui.textColor()});
        } else if (const MissionScript *script = findMissionScript(level.shortName, side); _flowWon && script && _run)
            for (const MissionScript::Objective &o : script->objectives) {
                const MissionRun::State st = _run->objectiveState(o.id);
                if (st == MissionRun::State::kHidden)
                    continue;
                const std::string *t = _table.find(o.id);
                const std::string line = "MISSION OBJECTIVE: " + (t ? *t : std::to_string(o.id)) +
                                         (st == MissionRun::State::kComplete ? " - COMPLETE" : " - INCOMPLETE");
                for (const std::string &l : _ui.wrapSmall(line, w - 2 * kPanelInset))
                    lines.push_back({l, st == MissionRun::State::kComplete ? _ui.brightColor() : _ui.textColor()});
            }
        const int h = kPanelTitleH + int(lines.size()) * lh + lh + kReportFoot;
        const int x = std::min(_screen.w / 2 + kReportMargin, _screen.w - w - kReportRight);
        const int y = (_screen.h - h) / 2;
        _ui.drawPanel(_screen, x, y, w, h, "MISSION REPORT");
        for (size_t i = 0; i < lines.size(); ++i)
            _ui.drawSmall(_screen, x + kPanelInset, y + kPanelFirstLine + int(i) * lh, lines[i].first, lines[i].second);
        // CONTINUE, bottom right.
        const std::string label = "CONTINUE";
        const int bw = _ui.smallWidth(label) + 2 * kContinuePadX;
        const int bh = lh + 2 * kContinuePadY;
        _continue = {_screen.w - bw - kContinueRight, _screen.h - bh - kContinueFoot, bw, bh};
        fillRect(_screen, _continue.x, _continue.y, bw, bh, Color{10, 20, 40});
        frameRect(_screen, _continue.x, _continue.y, bw, bh, _ui.textColor());
        _ui.drawSmall(_screen, _continue.x + kContinuePadX, _continue.y + kContinuePadY, label, _ui.brightColor());
        return;
    }
    // The debriefing's first scene: the race's emblem over the whole screen.
    if (_flow == Flow::kDebriefing) {
        if (auto e = _emblems.find(side); e != _emblems.end())
            blit(e->second, 0, 0, _screen.w, _screen.h);
        return;
    }
    // The loading boxes: the three emblems, and a box with the lines.
    const int ew = _screen.w / 4;
    const int eh = ew * 3 / 4;
    const int gap = _screen.w / 16;
    const int ex = (_screen.w - 3 * ew - 2 * gap) / 2;
    const int ey = _screen.h / 6;
    int k = 0;
    for (char e : {'F', 'K', 'R'}) {
        if (auto it = _emblems.find(e); it != _emblems.end())
            blit(it->second, ex + k * (ew + gap), ey, ew, eh);
        ++k;
    }
    const uint64_t length = _flow == Flow::kStarting ? kStartingMs : kLoadingMs;
    const uint64_t since = _flowStartMs == kFlowUnstarted || _nowMs < _flowStartMs ? 0 : _nowMs - _flowStartMs;
    const int done = int(std::min<uint64_t>(100, since * 100 / std::max<uint64_t>(1, length)));
    std::vector<std::string> lines = {"STARTING COLONY SYSTEMS", levelLabel(),
                                      _flow == Flow::kLoading ? "READYING THE BRIEFING" : "READYING THE MAP",
                                      "LOADING COMMAND ROUTINES", "BRINGING THE OFFICERS ON STATION"};
    lines.push_back("DONE " + std::to_string(done) + "%");
    const int w = std::max(240, _screen.w / 3);
    const int h = kPanelTitleH + int(lines.size()) * lh;
    const int x = (_screen.w - w) / 2;
    const int y = ey + eh + _screen.h / 12;
    _ui.drawPanel(_screen, x, y, w, h, "LOADING");
    for (size_t i = 0; i < lines.size(); ++i)
        _ui.drawSmall(_screen, x + kPanelInset, y + kPanelFirstLine + int(i) * lh, lines[i],
                      i == 1 ? _ui.brightColor() : _ui.textColor());
}

} // namespace reluva::newworlds
