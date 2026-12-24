// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/ui/mission_surface.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/pages/viewers.h"

#include <algorithm>

namespace reluva::newworlds {

namespace {

const char *sideName(char side) {
    switch (side) {
    case 'K':
        return "the Klingons";
    case 'R':
        return "the Romulans";
    default:
        return "the Federation";
    }
}

} // namespace

MissionViewer::MissionViewer(System &sys, Surface &screen, const Archives &archives, std::vector<Level> levels,
                             audio::Mixer *mixer, const std::filesystem::path &gameDir)
    : Mission(sys, screen, archives, std::move(levels), mixer, gameDir), _mapPage(sys, _view, archives) {
}

void MissionViewer::activate() {
    _mapPage.forgetTitle(); // (another page's was up)
    if (!_shown) {
        show(0);
        return;
    }
    if (_hasMap)
        _view.redraw();
    if (_music)
        startMusic();
    redraw();
    updateTitle();
}

void MissionViewer::missionShown() {
    if (_music)
        startMusic();
}

void MissionViewer::handleEvent(const Event &ev) {
    if (Mission::handleEvent(ev))
        return;
    // A run's briefing (or play) is its mission's, as whom it started:
    // the keys that pick another mission or side, or start another play,
    // wait until it's over.
    if (_flow != Flow::kNone && ev.type == EventType::kKeyDown &&
        (ev.key == key::kLeft || ev.key == key::kRight || ev.key == 'j' || ev.key == 'x' || ev.key == 'z' ||
         ev.key == 'c' || ev.key == 'g' || ev.key == key::kF1 + 2))
        return;
    if (ev.type == EventType::kKeyDown && ev.key == 'g') {
        startFlow();
        return;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kF1 + 2) {
        startPlay();
        return;
    }
    if (ev.type != EventType::kKeyDown) {
        if (_hasMap)
            _mapPage.handleEvent(ev);
        return;
    }
    const int n = int(_missions.size());
    const int sides = int(missionSides(_missions[size_t(_current)].shortName).size());
    switch (ev.key) {
    case key::kRight:
        show((_current + 1) % n);
        return;
    case key::kLeft:
        show((_current + n - 1) % n);
        return;
    case key::kDown:
    case key::kPageDown:
        if (_page + 1 < int(_pages.size()))
            ++_page, _briefing = true;
        break;
    case key::kUp:
    case key::kPageUp:
        if (_page > 0)
            --_page, _briefing = true;
        break;
    case 'b':
        _briefing = !_briefing;
        break;
    case 'k':
        setCadetMode(!cadetMode());
        break; // the next mission played
    case 'u':  // the carried capacity back to a fresh session's
        if (!_playing)
            _carried = {};
        break;
    case key::kReturn:
        if (_running)
            startStep(_step + 1);
        else
            startBriefing();
        break;
    case key::kBackspace:
        stopBriefing();
        break;
    case 'x':
        stepScript();
        break;
    case 'z':
        stopScript();
        break;
    case 'i':
        _interface = !_interface;
        break;
    case 'c':
        _colonyShown = !_colonyShown;
        showColony();
        break;
    case 'v':
        if (_colony && !_colony->buildings().empty())
            _view.lookAt(_colony->buildings()[0].a, _colony->buildings()[0].b, true);
        break;
    case 'j':
        if (sides < 2)
            return;
        _side = (_side + 1) % sides;
        loadSide();
        break;
    case key::kSpace:
        if (clipPlaying())
            stopClip();
        else
            playClip(_clip);
        break;
    case 'n':
        if (!_clips.empty())
            playClip((_clip + 1) % int(_clips.size()));
        break;
    case 'p':
        if (!_clips.empty())
            playClip((_clip + int(_clips.size()) - 1) % int(_clips.size()));
        break;
    case 'm':
        _music = !_music;
        _soundStatus.clear();
        if (_music)
            startMusic();
        else
            stopMusic();
        break;
    default:
        if (_hasMap)
            _mapPage.handleEvent(ev);
        return;
    }
    redraw();
    updateTitle();
}

void MissionViewer::update(uint64_t nowMs) {
    // (Each scene drawn anew changes the map's part of the title.)
    const unsigned drawn = _view.drawCount();
    Mission::update(nowMs);
    if (_view.drawCount() != drawn)
        updateTitle();
}

// Under the briefing: the script's walk, the briefing's step, or the
// briefing's text, a page at a time.
void MissionViewer::drawNotes() {
    // Lay the page out in lines, word-wrapped to the panel.
    struct Line {
        std::string text;
        Color color;
    };
    std::vector<Line> lines;
    const int width = _screen.w - 4 * kPanelMargin;
    auto wrap = [&](const std::string &text, Color color) {
        size_t start = 0;
        while (start <= text.size()) {
            const size_t end = std::min(text.find('\n', start), text.size());
            const std::string para = text.substr(start, end - start);
            std::string line;
            size_t i = 0;
            while (i < para.size()) {
                const size_t space = std::min(para.find(' ', i), para.size());
                const std::string word = para.substr(i, space - i);
                const std::string next = line.empty() ? word : line + " " + word;
                if (!line.empty() && measure(next) > width) {
                    lines.push_back({line, color});
                    line = word;
                } else
                    line = next;
                i = space + 1;
            }
            lines.push_back({line, color});
            start = end + 1;
        }
    };
    if (_run && !_running) {
        // The mission's objectives, then its latest messages.
        wrap("OBJECTIVES", kHeadingColor);
        const MissionScript *script = findMissionScript(_missions[size_t(_current)].shortName, side());
        for (const MissionScript::Objective &o : script->objectives) {
            const MissionRun::State st = _run->objectiveState(o.id);
            if (st == MissionRun::State::kHidden)
                continue;
            const std::string *text = _table.find(o.id);
            wrap(std::string(st == MissionRun::State::kComplete ? "[done] " : "[    ] ") +
                     (text ? *text : "objective " + std::to_string(o.id)),
                 st == MissionRun::State::kComplete ? kNoteColor : kTextColor);
        }
        if (!_log.empty())
            wrap("COMMUNICATIONS " + std::to_string(_log.size()), kHeadingColor);
        for (size_t i = _log.size() > 4 ? _log.size() - 4 : 0; i < _log.size(); ++i)
            wrap(_log[i].first + ": " + _log[i].second, kTextColor);
        lines.push_back({_walkNote + " (X: next; Z: stop)", kNoteColor});
    } else if (_running) {
        if (_flow != Flow::kBriefing)
            lines.push_back({"briefing " + std::to_string(_step + 1) + "/" + std::to_string(_script.size()) +
                                 " (Enter: next; Backspace: stop)",
                             kNoteColor});
    } else if (!_status.empty())
        wrap(_status, kNoteColor);
    else if (!_pages.empty()) {
        const Page &page = _pages[size_t(_page)];
        if (!page.heading.empty())
            wrap(page.heading, kHeadingColor);
        wrap(page.text, kTextColor);
        lines.push_back(
            {"page " + std::to_string(_page + 1) + "/" + std::to_string(_pages.size()) + " (Up/Down; B hides)",
             kNoteColor});
    }
    if (lines.empty())
        return;

    // A dark panel along the bottom, as tall as the page (or the screen).
    const int lh = lineHeight();
    const int maxLines = std::max(1, (_screen.h - 4 * kPanelMargin) / lh);
    if (int(lines.size()) > maxLines) {
        lines.resize(size_t(maxLines));
        lines.back() = {"...", kNoteColor};
    }
    const int height = int(lines.size()) * lh + 2 * kPanelMargin;
    const int top = _screen.h - kPanelMargin - height;
    dimRect(_screen, kPanelMargin, top, _screen.w - 2 * kPanelMargin, _screen.h - kPanelMargin - top, Color{8, 12, 28});
    for (size_t i = 0; i < lines.size(); ++i)
        drawText(2 * kPanelMargin, top + kPanelMargin + int(i) * lh, lines[i].text, lines[i].color);
}

std::string MissionViewer::title(const std::string &mapTitle) const {
    if (_missions.empty())
        return {};
    const Level &level = _missions[size_t(_current)];
    const std::vector<char> sides = missionSides(level.shortName);
    std::string t = "New Worlds Missions " + std::to_string(_current + 1) + "/" + std::to_string(_missions.size()) +
                    ": " + level.shortName + " \"" + level.title + "\", " + std::to_string(level.maxPlayers) +
                    (level.maxPlayers == 1 ? " player" : " players") + (level.commentedOut ? " (not listed)" : "");
    if (sides.size() > 1)
        t += std::string(", as ") + sideName(side()) + " (J: side)";
    if (!levelReached(_progress, _missions, level.shortName, side()))
        t += " (not reached yet: game.ini)";
    t += cadetMode() ? "; Cadet mode (K)" : "";
    if (!(_carried == CarriedCapacity{}))
        t += "; capacity carried " + std::to_string(_carried.capacity) +
             (_carried.bank ? " (+" + std::to_string(_carried.bank) + " banked)" : "") + " (U: 50)";
    t += _hasMap ? "; " + _mapName : "";
    if (!_mapNote.empty())
        t += " (" + _mapNote + ")";
    if (_clips.empty())
        t += "; no voice clips";
    else {
        t += "; voice " + std::to_string(_clip + 1) + "/" + std::to_string(_clips.size()) + " " + _clips[size_t(_clip)];
        t += clipPlaying() ? " [playing]" : " (Space: play)";
    }
    if (_colony)
        t += "; colony at " + std::to_string(_colonySite.a) + ":" + std::to_string(_colonySite.b) + " (" +
             _colonySite.source + "), " + std::to_string(_colony->buildings().size()) + " building" +
             (_colony->buildings().size() == 1 ? "" : "s") + (_colonyShown ? "" : ", hidden (C)");
    else if (_hasMap)
        t += "; no colony site known";
    if (_playing && _world)
        t += "; playing: " + std::to_string(_world->selection().size()) + " selected (F1-F3: cameras, Escape: leave)";
    if (_playing && _economy)
        t += "; power " + std::to_string(int(_economy->powerSupply())) + "/" +
             std::to_string(int(_economy->powerDemand())) + " (B: build)";
    if (_run)
        t += "; script: " + _walkNote;
    if (_running)
        t += "; briefing step " + std::to_string(_step + 1) + "/" + std::to_string(_script.size()) +
             (hasRecordedBriefing(level.shortName, side()) ? "" : " (by the general rule)");
    if (_music && !_musicName.empty())
        t += " [music " + _musicName + "]";
    if (!_soundStatus.empty())
        t += " [" + _soundStatus + "]";
    // Then the map's own details: its archive, size and view settings.
    if (const size_t p = mapTitle.find(" ("); _hasMap && p != std::string::npos)
        t += mapTitle.substr(p);
    return t;
}

void MissionViewer::updateTitle() {
    if (!_missions.empty())
        _mapPage.setTitle(title(_mapPage.title())); // (only when it changed)
}

} // namespace reluva::newworlds
