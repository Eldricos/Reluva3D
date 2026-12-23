// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/ui/mission_surface.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/pages/viewers.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/game/selection_sets.h"

#include "graphics/font.h"
#include "engines/newworlds/formats/paths.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reluva::newworlds {

namespace {

// edge scrolling, units a tick
constexpr float kEdgeRamp = 80;
constexpr float kEdgeTop = 6400;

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
    : _sys(sys), _screen(screen), _archives(archives), _missions(std::move(levels)), _mixer(mixer),
      _map(sys, screen, archives) {
    _pageW = screen.w, _pageH = screen.h;
    _map.setLevels(_missions);
    _map.setOverlay([this] { drawBriefing(); });
    _map.setTitleFilter([this](const std::string &mapTitle) {
        _mapTitle = mapTitle;
        return title(mapTitle);
    });
    _fonts = loadGameFonts(_archives);
    loadBriefingArt();
    _textureFiles = listTextureFiles(_archives);
    for (const GameFont &f : _fonts)
        if (f.name == "fnt/fe8pt")
            _font = &f;

    std::error_code ec;
    if (!gameDir.empty())
        for (std::filesystem::recursive_directory_iterator it(gameDir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string ext = fs::toLower(fs::toUtf8(it->path().extension()));
            if (it->is_regular_file(ec) && (ext == ".mp3" || ext == ".wav"))
                _mediaFiles.emplace(upperCase(fs::toUtf8(it->path().stem())), it->path());
        }

    // Without any of the missions' maps or text there's nothing to show.
    const bool any = std::any_of(_missions.begin(), _missions.end(), [&](const Level &l) {
        for (const auto &a : _archives) {
            for (const std::string &name : missionMapNames(l.shortName))
                if (a->find(name))
                    return true;
            for (char side : missionSides(l.shortName))
                if (const std::string table = missionTableName(l.shortName, side); !table.empty() && a->find(table))
                    return true;
        }
        return false;
    });
    if (!any)
        _missions.clear();
}

// The game's sun clock (0x844e32: +4 a tick, 0x52d406, from 0 as the
// program starts, never reset; the sun due south at 0, 45 degrees up,
// turning anticlockwise, one turn in 819 s: 0x52d4e3): the ticks of every
// briefing and mission world this run, counted as they go (a world new or
// loaded counts on from where the last left off).
int MissionViewer::sunTick(const World *world, int tick) {
    if (world != _sunWorld || tick < _sunLastTick)
        _sunWorld = world;
    else
        _sunTicks += uint32_t(tick - _sunLastTick);
    _sunLastTick = tick;
    return int(_sunTicks & 0x3fff);
}

void MissionViewer::activate() {
    _map.forgetTitle(); // (another page's was up)
    if (!_shown) {
        _shown = true;
        show(0);
        return;
    }
    if (_hasMap)
        _map.activate();
    if (_music)
        startMusic();
    redraw();
    updateTitle();
}

void MissionViewer::fitScreen() {
    // (A mission's run, its briefing too, at the game's own size: the
    // recordings show the briefings at GAMEXRES x GAMEYRES.)
    const bool big = (_playing || _flow != Flow::kNone) && _playW > 0 && _playH > 0;
    const int w = big ? _playW : _pageW;
    const int h = big ? _playH : _pageH;
    if (w <= 0 || h <= 0 || (_screen.w == w && _screen.h == h))
        return;
    _screen.create(w, h, PixelFormat::kRGBA32);
    _map.redraw();
    _dirty = true;
}

void MissionViewer::deactivate() {
    stopClip();
    {
        const bool was = _playing;
        const Flow wasFlow = _flow;
        _playing = false, _flow = Flow::kNone; // (the page's size for the other viewers)
        fitScreen();
        _playing = was, _flow = wasFlow;
    }
    if (_mixer)
        _mixer->stop(_musicHandle), _mixer->stop(_buildingClipHandle);
    _musicHandle = audio::kNoSound;
}

void MissionViewer::show(int index) {
    stopPlay();
    stopClip();
    _soundStatus.clear();
    _current = index;
    _side = 0;
    const Level &level = _missions[size_t(_current)];
    _hasMap = false;
    _mapName.clear();
    _mapNote.clear();
    _mapTitle.clear();
    const std::vector<std::string> names = missionMapNames(level.shortName);
    for (size_t i = 0; i < names.size() && !_hasMap; ++i)
        if (_map.showMap(names[i])) {
            _hasMap = true;
            _mapName = names[i];
            if (!level.shortName.empty() && (level.shortName[0] == 'C' || level.shortName[0] == 'c'))
                _mapNote = "the map its recording fits";
            else if (i > 0)
                _mapNote = "mission 12's map, whose world the briefing names";
        }
    if (!_hasMap)
        _mapNote = "no " + names[0] + " in these archives";
    else
        _map.setPlanet(missionPlanet(level.shortName));
    loadSide();
    if (_music)
        startMusic();
    redraw();
    updateTitle();
}

void MissionViewer::loadSide() {
    stopPlay();
    stopScript();
    stopBriefing();
    stopClip();
    _page = _clip = 0;
    _pages.clear();
    _clips.clear();
    _status.clear();
    const Level &level = _missions[size_t(_current)];
    const char side = this->side();
    _tableName = missionTableName(level.shortName, side);

    _table = StringTable{};
    StringTable &table = _table;
    if (_tableName.empty())
        _status = "no briefing known for this mission";
    else {
        _status = "no " + _tableName + " in these archives";
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find(_tableName)) {
                std::vector<uint8_t> data;
                if (Error err = a->read(*e, data))
                    _status = err.message;
                else if (Error err2 = table.parse(data))
                    _status = err2.message;
                else
                    _status.clear();
                break;
            }
    }
    // Pages in the table's order: a "~HEADING~" string each, and the plain
    // strings between them (the title and stardate first, the objectives
    // as listed in game last) run together.
    for (const StringTable::String &s : table.strings()) {
        const size_t close = s.text.size() > 1 && s.text[0] == '~' ? s.text.find('~', 1) : std::string::npos;
        if (close != std::string::npos) {
            std::string heading = s.text.substr(1, close - 1);
            std::replace(heading.begin(), heading.end(), '\t', ' ');
            _pages.push_back({std::move(heading), s.text.substr(close + 1), s.id});
            continue;
        }
        if (_pages.empty() || !_pages.back().heading.empty())
            _pages.push_back({{}, {}, s.id});
        Page &page = _pages.back();
        page.text += (page.text.empty() ? "" : "\n") + s.text;
    }

    for (const auto &[stem, path] : _mediaFiles)
        if (fs::toLower(fs::toUtf8(path.extension())) == ".mp3" && isMissionClip(stem, level.shortName, side))
            _clips.push_back(stem);
    std::sort(_clips.begin(), _clips.end(), clipBefore);
    _script = briefingScript(level.shortName, side, _table, _clips);
    // Clips a step names from elsewhere in the game folder (the tutorials'
    // own, in MISC) join the mission's.
    for (const BriefingStep &st : _script)
        if (!st.clip.empty() && _mediaFiles.count(st.clip) &&
            std::find(_clips.begin(), _clips.end(), st.clip) == _clips.end())
            _clips.push_back(st.clip);
    loadStarSystem();
    startColony();
}

void MissionViewer::startColony() {
    _colony.reset();
    _colonySite = {};
    if (_hasMap) {
        const Level &level = _missions[size_t(_current)];
        const char side = this->side();
        ColonyGround ground{_map.blocksWide(), _map.blocksHigh(),
                            [this](int bx, int by) { return _map.depositAt(bx, by); },
                            [this](int a, int b) { return _map.groundAt(a, b); },
                            [this](const std::string &model) { return _map.modelSize(model); }};
        // The colony the mission places (the executable's), its hub first;
        // else one round the site the recordings give.
        // (Each on its footprint's middle, as the game and the simulation
        // put it: MissionSim::placedColony. R8's hub stands half a tile
        // north-west of its record's spot, as a recording shows against
        // the ground.)
        std::vector<ColonyBuilding> placed = MissionSim::placedColony(level.shortName, side);
        if (!placed.empty() && placed[0].name == "colony-hub") {
            _colonySite = {placed[0].a, placed[0].b, "the mission's own placements (exe.md)"};
            _colony = std::make_unique<ColonyLayout>(side, std::move(ground));
            _colony->startWith(placed);
        } else {
            _colonySite = colonySite(level.shortName, side);
            if (_colonySite.a >= 0) {
                _colony = std::make_unique<ColonyLayout>(side, std::move(ground));
                if (!_colony->start(_colonySite.a, _colonySite.b))
                    _colony.reset();
            }
        }
    }
    showColony();
}

namespace {

// A building model's type scale (CombatType::scale): the first building
// type drawn with it (1 if none).
float buildingScale(const std::string &model) {
    static const std::map<std::string, float> kScales = [] {
        std::map<std::string, float> m;
        for (int id = 1; id < 400; ++id)
            if (const CombatType *t = combatType(id); t && t->building && *t->model && t->scale > 0)
                m.try_emplace(t->model, t->scale);
        return m;
    }();
    const auto it = kScales.find(model);
    return it == kScales.end() ? 1.0f : it->second;
}

} // namespace

void MissionViewer::showColony() {
    std::vector<MapViewer::Building> buildings;
    // In play, each has the side's construction bee to work on it while
    // it goes up.
    std::string bee;
    if (_economy)
        bee = beeModels(side()).construction;
    if (_colony && _colonyShown)
        for (size_t i = 0; i < _colony->buildings().size(); ++i) {
            const ColonyBuilding &c = _colony->buildings()[i];
            // A destroyed one is left as its flattened wreck; a site
            // cancelled is gone (kept in the list, the progress shown by
            // its place in it).
            const int object = i < colonyObjects().size() ? colonyObjects()[i] : 0;
            // Where the simulation stands it: its record's spot snapped to
            // its footprint (placement.cpp snapped, as the game places it;
            // R8's hub half a tile north-west of its record, as a recording
            // shows against the ground).
            int a = c.a;
            int b = c.b;
            if (const Unit *u = object > 0 && _world ? _world->unit(object) : nullptr)
                a = int(std::lround(u->y / MapViewer::kBlockUnits * 8)),
                b = int(std::lround(u->x / MapViewer::kBlockUnits * 8));
            buildings.push_back({c.model, a, b, 0,
                                 object == -2 ? -1.0f
                                 : object < 0 ? 0.0f
                                              : 1.0f,
                                 object < 0 ? std::string() : bee, 0});
        }
    // The other sides' buildings (an AI colony's sites going up with its
    // construction bee), and the player's own the colony doesn't hold.
    _shownBuildings = 0;
    _play.otherBuildings.clear();
    if (_world)
        for (const Unit &u : _world->units())
            if (drawnFromWorld(u)) {
                const std::string otherBee = u.built >= 1 ? std::string() : beeModels(u.side).construction;
                buildings.push_back({u.kind.model, int(std::lround(u.y / MapViewer::kBlockUnits * 8)),
                                     int(std::lround(u.x / MapViewer::kBlockUnits * 8)), 0, u.built, otherBee});
                buildings.back().scale = -objectScale(u.type, u.x, u.y); // (its own: kept below)
                _play.otherBuildings.push_back({u.id, u.built});
                ++_shownBuildings;
            }
    // A briefing's: the starting world's other buildings, every side's
    // (the player's own colony is the layout's, above).
    if (!_world && _briefingWorld) {
        const std::vector<int> &ours = _briefingWorld->colonyObjects();
        const int me = _briefingWorld->playerSlot();
        for (const Unit &u : _briefingWorld->world().units())
            if (u.building && !u.kind.model.empty() && !(u.cloaked && u.slot != me) &&
                std::find(ours.begin(), ours.end(), u.id) == ours.end()) {
                buildings.push_back({u.kind.model, int(std::lround(u.y / MapViewer::kBlockUnits * 8)),
                                     int(std::lround(u.x / MapViewer::kBlockUnits * 8)), 0, 1.0f, std::string(), 0});
                buildings.back().scale = -objectScale(u.type, u.x, u.y);
            }
    }
    // (A world object's scale its own, marked negative above; the colony's
    // by its model's type.)
    for (MapViewer::Building &b : buildings)
        b.scale = b.scale < 0 ? -b.scale : buildingScale(b.model);
    _buildingsShown = buildings.size();
    _map.setBuildings(buildings);
    showProgress();
}

bool MissionViewer::hubPosition(float &x, float &y) const {
    if (!_colony || _colony->buildings().empty())
        return false;
    const ColonyBuilding &hub = _colony->buildings()[0];
    x = float(hub.b) / 8 * MapViewer::kBlockUnits;
    y = float(hub.a) / 8 * MapViewer::kBlockUnits;
    // (In play, where the simulation stands it.)
    if (const Unit *u =
            !colonyObjects().empty() && colonyObjects()[0] > 0 && _world ? _world->unit(colonyObjects()[0]) : nullptr)
        x = u->x, y = u->y;
    return true;
}

// Play: the colony's starting units by the hub (four of the side's ground
// scouts, as F1 and R1 start with four vehicles of one kind), the game's
// camera over it, the interface up.
void MissionViewer::startPlay() {
    // Play's Tricorders are new ones (the game makes the mission's world
    // afresh, its Tricorders with it): whatever the briefing's steps set,
    // the ring hatch, Relief, X2.
    _map.setTricorderScheme(0);
    _tricorderZoom = 1;
    _tricorderView = 1;
    if (!_hasMap || _running)
        return;
    const Level &level = _missions[size_t(_current)];
    // The colony as it starts (the mission's own, else round its site),
    // and the mission played on the shared simulation (mission_sim.h).
    _colonyShown = true;
    startColony();
    ColonyMap ground{[this](int bx, int by) { return _map.depositAt(bx, by); },
                     [this](int bx, int by) { return _map.depositAmount(bx, by); }};
    _carryIn = _carried;
    _sim = std::make_unique<MissionSim>(level.shortName, side(), _map.terrain(), ground, _map.blocksWide(),
                                        _map.blocksHigh(),
                                        _colony ? _colony->buildings() : std::vector<ColonyBuilding>{}, _carryIn);
    _sim->useModels(_archives);
    _world = &_sim->world();
    _economy = &_sim->economy();
    _ai = &_sim->ai();
    _fieldWork = &_sim->fieldWork();
    _research = &_sim->research();
    _effects = &_sim->effects();
    // (Meteors already falling, a savestate's, keep quiet.)
    _meteorsHeard = 0;
    _meteorsLanded.clear();
    for (const ScriptEffects::Spark &sp : _effects->sparks()) {
        _meteorsHeard = std::max(_meteorsHeard, sp.serial);
        _meteorsLanded.insert(sp.serial);
    }
    _fog = &_sim->fog();
    _pageRun.reset();
    _run = _sim->run();
    _playerSlot = _sim->playerSlot();
    resetPlayUi();
    _walk.clear();
    // What the script said as the mission began.
    for (const MissionSim::Said &said : _sim->takeSaid())
        deliver(said.fired, said.out);
    float hx = _map.worldWidth() / 2;
    float hy = _map.worldHeight() / 2;
    hubPosition(hx, hy);
    _playing = true;
    _map.setPlayCamera(true);
    _interface = true;
    _ambientRng.seed(kAmbientSeed);
    _briefing = false;
    _lastTickMs = _nowMs;
    _play.slideStartMs = _nowMs; // (the panels slide in from here)
    // The game's start (0x4de9d0): camera mode 2, the eye 15000 up (its
    // height in the world, not over the ground) looking 45 degrees down
    // towards north; a few ticks in, the jump to the side's hub (0x54dcf0,
    // 0x54dba0): the eye 12000 south of it, so the middle of the screen is
    // 3000 north of it on level ground, as a recording of R8 shows.
    constexpr float kStartEyeZ = 15000;
    _map.setView(MapViewer::View::kClose);
    _map.jumpTo(hx, hy, kStartEyeZ);
    _map.setDistanceFog(true);
    // NEW WORLDS' first content: the level's last selection set with a
    // member (the HUD builder, 0x5292f4).
    if (_world) {
        auto members = [&](const std::string &label) {
            int n = 0;
            for (const Unit &u : _world->units())
                n += u.slot == _playerSlot && u.label == label;
            return n;
        };
        const std::string set = startingSelectionSet(level.shortName, _playerSlot, members);
        if (!set.empty())
            for (const Unit &u : _world->units())
                if (u.slot == _playerSlot && u.label == set)
                    _play.startSet.push_back(u.id);
    }
    showColony();
    showUnits();
    redraw();
    updateTitle();
}

const std::vector<int> &MissionViewer::colonyObjects() const {
    static const std::vector<int> kNone;
    return _sim ? _sim->colonyObjects() : kNone;
}

const std::vector<int> &MissionViewer::structureIds() const {
    static const std::vector<int> kNone;
    return _sim ? _sim->structureIds() : kNone;
}

const std::map<std::string, int> &MissionViewer::beesHoused() const {
    static const std::map<std::string, int> kNone;
    return _sim ? _sim->beesHoused() : kNone;
}

// What play's panels show and what they're waiting on, as a mission
// starts: nothing open, picked or asked, so none of it outlives its play;
// the script's messages and note with it.
void MissionViewer::resetPlayUi() {
    _play = PlayUi{};
    _log.clear();
    _logFaces.clear();
    _walkNote.clear();
}

void MissionViewer::stopPlay() {
    if (!_playing)
        return;
    _playing = false;
    _map.setPlayCamera(false);
    _map.setPointer(-1, -1);
    // The capacity the player's colony has as the mission ends, won, lost
    // or left, is the next one's (the game never resets it), with what the
    // debriefing's scene adds: the mission's starting housing once more.
    if (_economy)
        _carried = _economy->debriefed();
    _map.stopFollowing();
    if (_mixer)
        _mixer->stop(_stingHandle), _mixer->stop(_buildingClipHandle);
    _world = nullptr, _economy = nullptr, _ai = nullptr, _fieldWork = nullptr;
    _research = nullptr, _effects = nullptr, _fog = nullptr, _run = nullptr;
    _sim.reset();
    resetPlayUi();
    _map.setGhost({}, 0, 0, false);
    _map.setUnits({});
    _map.setDistanceFog(false);
    _map.unlock();
    // The mission's colony as it starts again, not the one played (the
    // player's buildings and the other sides', with no world behind them).
    startColony();
    redraw();
    updateTitle();
}

void MissionViewer::handleEvent(const Event &ev) {
    if (_missions.empty())
        return;
    // A mission's run: CONTINUE (or Return) after the report goes on to the
    // next mission, or plays a lost one again; Escape leaves it at any stage.
    if (_flow != Flow::kNone) {
        const bool key = ev.type == EventType::kKeyDown;
        if (key && ev.key == key::kEscape && !(_flow == Flow::kPlaying && _playing)) {
            endFlow();
            return;
        }
        if (_flow == Flow::kReport) {
            const bool onContinue = ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft &&
                                    _continue.contains(ev.mouseX, ev.mouseY);
            if (onContinue || (key && ev.key == key::kReturn))
                continueFlow();
            return;
        }
        if (flowScreen())
            return;
        // The briefing: MISSION starts play; NEXT, or Return, the next
        // scene (Return on the last starts play too).
        if (_flow == Flow::kBriefing && _running) {
            auto on = [&](const Rect &r) {
                return ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft &&
                       r.contains(ev.mouseX, ev.mouseY);
            };
            if (on(_missionButton) || (key && ev.key == key::kReturn && onLastStep())) {
                stopBriefing();
                return;
            }
            if ((on(_nextButton) || (key && ev.key == key::kReturn)) && !onLastStep()) {
                startStep(_step + 1);
                return;
            }
        }
    }
    if (_playing && playEvent(ev))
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
            _map.handleEvent(ev);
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
            _map.lookAt(_colony->buildings()[0].a, _colony->buildings()[0].b, true);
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
            _map.handleEvent(ev);
        return;
    }
    redraw();
    updateTitle();
}

void MissionViewer::update(uint64_t nowMs) {
    if (_missions.empty())
        return;
    fitScreen();
    _nowMs = nowMs;
    // The briefing moves on once its step's clip has ended and its time is
    // up (0x4d78e0): after its dialogs' 500 ms fade if it showed any, else
    // at once (0x4d8130). A recording of J6 Romulan with its sound bears it
    // out (the next clip 0.47-1.06 s after one with dialogs, 0.05-0.07 s
    // after one without); a J6 Federation one had about a second each,
    // its sound's own delays. In a mission's run the last scene stays up
    // until MISSION.
    const BriefingStep *cur = _step >= 0 && size_t(_step) < _script.size() ? &_script[size_t(_step)] : nullptr;
    const uint64_t kStepGapMs = cur && ((cur->page && cur->textSlot) || cur->sceneSlot) ? 500 : 0;
    if (_running && !_stepDoneMs && (_stepEndMs ? nowMs >= _stepEndMs : !clipPlaying() && nowMs >= _stepMinimumMs))
        _stepDoneMs = nowMs;
    if (_running && _stepDoneMs && nowMs >= _stepDoneMs + kStepGapMs && !(_flow == Flow::kBriefing && onLastStep()))
        startStep(_step + 1);
    // (Drawn afresh while its dialogs fade.)
    if (_running && (nowMs - _stepStartMs < 250 || (_stepDoneMs && nowMs - _stepDoneMs < 550)))
        _dirty = true;
    // The briefing's world runs as the briefing plays (the game's briefing
    // is over its live world: F1's Taubat patrols drive their rounds past
    // F1013's camera, their AI's unnamed orders running from the start),
    // its units drawn where they are; the step's camera on its object as
    // it moves.
    if (_running && _briefing && !_playing && _briefingWorld) {
        // (The followed ground units round their patrols' points, from
        // their step on: a scene's move node sets its unit off as the step
        // naming it starts, 0x5b7190; till then it stands at its start.)
        for (auto &[scene, unit] : _sceneUnits)
            if (const BriefingScene *sc = briefingScene(scene);
                sc && sc->ways > 0 && (unit.second > 0 || _script[size_t(_step)].scene == scene))
                if (const Unit *u = _briefingWorld->world().unit(unit.first)) {
                    const int at = std::max(0, unit.second - 1) % sc->ways;
                    const float wx = float(sc->way[at][1]) / 8 * MapViewer::kBlockUnits;
                    const float wy = float(sc->way[at][0]) / 8 * MapViewer::kBlockUnits;
                    if (unit.second == 0)
                        unit.second = 1; // (set off: its first point next)
                    else if (std::hypot(u->x - wx, u->y - wy) < 400)
                        ++unit.second;
                    else if (!u->moving())
                        _briefingWorld->world().moveTo(unit.first, wx, wy);
                }
        if (_briefingSimMs && nowMs > _briefingSimMs)
            _briefingWorld->advance(std::min(0.25, double(nowMs - _briefingSimMs) / 1000));
        _briefingSimMs = nowMs;
        // (The sun's and the environment maps' clock: the game's one tick
        // counter, run on through the briefing and play, 0x52d406.)
        _map.setEnvironmentTick(sunTick(&_briefingWorld->world(), _briefingWorld->world().tick()), kSunAtZero);
        _map.setKnockedDown(_briefingWorld->world().knockedDown());
        if (_stepOnMap && _script[size_t(_step)].scene < 0)
            _map.setUnits(briefingVehicles());
        if (_orbiting && _cameraUnit > 0)
            if (const Unit *u = _briefingWorld->world().unit(_cameraUnit)) {
                const float dx = u->x - _orbitX;
                const float dy = u->y - _orbitY;
                if (dx * dx + dy * dy > 1) {
                    _orbitZ += _map.heightAt(u->x, u->y) - _map.heightAt(_orbitX, _orbitY);
                    _orbitX = u->x, _orbitY = u->y;
                    const float l = std::hypot(dx, dy);
                    _orbitDirX = dx / l, _orbitDirY = dy / l; // (its way, as it moves)
                }
            }
    } else
        _briefingSimMs = 0;
    // A briefing scene's unit flies its path (from when the camera first
    // follows it), the camera with it.
    if (_running && _stepOnMap && _script[size_t(_step)].scene >= 0)
        flyScene(_script[size_t(_step)].scene, nowMs);
    // The galaxy and models turn slowly too.
    if (_running && !_stepOnMap &&
        (_script[size_t(_step)].view == BriefingView::kGalaxy || _script[size_t(_step)].view == BriefingView::kModel ||
         _script[size_t(_step)].view == BriefingView::kStarSystem) &&
        nowMs - _lastTurnMs >= 100) {
        _lastTurnMs = nowMs;
        _dirty = true;
    }
    // A ground step's camera circles its object; the other map views turn
    // slowly about their target.
    if (_running && _stepOnMap && _orbiting) {
        orbitCamera(nowMs);
    } else if (_running && _stepOnMap && nowMs - _lastTurnMs >= 100) {
        _map.turn(float(nowMs - _lastTurnMs) * kBriefingTurn);
        _lastTurnMs = nowMs;
    }
    // The mission's run (G): each stage after its time.
    {
        if (_flowStartMs == kFlowUnstarted)
            _flowStartMs = nowMs;
        const uint64_t since = nowMs - _flowStartMs;
        if (_flow == Flow::kLoading && since >= kLoadingMs) {
            if (!_script.empty()) {
                _flow = Flow::kBriefing;
                startBriefing();
            } else {
                _flow = Flow::kStarting;
                _flowStartMs = nowMs;
            }
        } else if (_flow == Flow::kStarting && since >= kStartingMs) {
            _flow = Flow::kPlaying;
            startPlay();
        } else if (_flow == Flow::kDebriefing && since >= kDebriefLogoMs) {
            _flow = Flow::kReport;
        }
        if (flowScreen())
            _dirty = true;
    }
    if (_playing && _sim && _flow != Flow::kDebriefing && _flow != Flow::kReport) {
        const double dt = _play.paused || _unfocused ? 0.0 : std::min(double(nowMs - _lastTickMs) / 1000.0, 0.25);
        _lastTickMs = nowMs;
        // The mission moves on (mission_sim.h); the screen shows what it
        // did and what its script said. (Only a whole tick moves anything:
        // the map is drawn anew when what it shows changed, the panels
        // when the mission moved on.)
        const double clock = _sim->clock();
        _sim->advance(dt, [this] {
            noteBees();
            ambientTick();
        });
        const bool advanced = _sim->clock() != clock;
        // The pointer on the screen's outermost pixels scrolls the
        // isometric cameras that way, speeding up 80 a tick to 6400.
        _edgeClock += dt * 20;
        for (; _edgeClock >= 1; _edgeClock -= 1) {
            const int ex = _mouseX <= 0 ? -1 : _mouseX >= _screen.w - 1 ? 1 : 0;
            const int ey = _mouseY <= 0 ? 1 : _mouseY >= _screen.h - 1 ? -1 : 0;
            if ((ex || ey) && _map.view() != MapViewer::View::kFirstPerson && _mouseSeen) {
                _edgeSpeed = std::min(kEdgeTop, _edgeSpeed + kEdgeRamp);
                _map.pan(float(ex) * _edgeSpeed, float(ey) * _edgeSpeed);
            } else if ((ex || ey) && _mouseSeen && _play.followed == 0) {
                // F1's free camera (exe.md#cameras): the side edges turn
                // it, the top and bottom raise and lower it.
                if (ex)
                    _map.gameKey(ex < 0 ? key::kKp0 + 4 : key::kKp0 + 6, _mouseX, _mouseY);
                if (ey && _edgeTicks++ % 4 == 0)
                    _map.gameKey(ey > 0 ? key::kKp0 + 7 : key::kKp0 + 1, _mouseX, _mouseY);
            } else {
                _edgeSpeed = 0;
            }
        }
        // What the player sees of the other sides follows the fog.
        std::set<int> others;
        for (const Unit &u : _world->units())
            if (drawnFromWorld(u))
                others.insert(u.id);
        if (others != _play.shownOthers) {
            _play.shownOthers = std::move(others);
            showColony();
        }
        // What moves is drawn on its way between ticks (drawnAt; the bees
        // from where noteBees found them as the last tick began), so as
        // time passes; under the full-screen Tricorder only as ticks run.
        if (advanced || (dt > 0 && !_play.tricorderFull))
            showUnits();
        if (advanced)
            redraw();
        combatStep();
        showProgress();
        for (const MissionSim::Said &said : _sim->takeSaid())
            deliver(said.fired, said.out);
        for (const std::string &v : _sim->takeVoices())
            speak(v);
        // F1 following an object: the camera on it, till it's gone.
        if (_map.following()) {
            const Unit *f = _world->unit(_play.followed);
            if (!f || f->hp <= 0 || _map.view() != MapViewer::View::kFirstPerson) {
                _map.stopFollowing();
            } else {
                const Pose at = drawnAt(*f);
                _map.follow(at.x, at.y, at.heading, f->kind.model);
            }
        }
        // A new selection: its first vehicle answers; MULTISELECTION starts
        // at its first page, nothing ticked.
        if (_world->selection() != _play.spokenSelection) {
            _play.spokenSelection = _world->selection();
            _play.multiTicked.clear();
            _play.multiPage = 0;
            if (!_play.spokenSelection.empty())
                unitSpeaks(_play.spokenSelection[0], 0);
        }
        updateGhost(); // the camera may have moved under the pointer
        if (_economy && nowMs / 1000 != (nowMs - uint64_t(dt * 1000)) / 1000)
            redraw(), updateTitle(); // the panels' figures (and the title's), once a second
        // The Tricorder's blips blink; a menu item clicked flashes.
        if (nowMs / 500 != _blinkPhase || nowMs - _play.menuFlash.second < 400)
            _blinkPhase = nowMs / 500, redraw();
    }
    // The full-screen Tricorder covers the map: it isn't drawn under it.
    _map.holdScene(_playing && _play.tricorderFull);
    if (mapInView())
        _map.update(nowMs);
    else if (_dirty && flowScreen()) {
        drawFlow();
        _dirty = false;
    } else if (_dirty) {
        if (_running)
            drawBackdrop(_script[size_t(_step)].view);
        else
            drawNoMap();
        drawBriefing();
        _dirty = false;
    }
    // A clip ending changes the title.
    const bool playing = clipPlaying();
    if (playing != _wasPlaying)
        updateTitle();
    _wasPlaying = playing;
}

// In play the map's scene changes mark it themselves (the units, the
// camera, the buildings): what play draws over it is all that's redrawn.
void MissionViewer::redraw() {
    if (mapInView() && _playing)
        _map.redrawOverlay();
    else if (mapInView())
        _map.redraw();
    else
        _dirty = true;
}

int MissionViewer::measure(std::string_view text) const {
    return _font ? _font->textWidth(text) : int(font::length(text)) * font::kAdvance;
}

int MissionViewer::lineHeight() const {
    return _font ? _font->lineHeight : font::kLineHeight;
}

void MissionViewer::drawText(int x, int y, std::string_view text, Color color) {
    if (_font)
        _font->drawText(_screen, x, y, text, color);
    else
        font::drawText(_screen, x, y, text, color);
}

void MissionViewer::drawNoMap() {
    fillScreen(_screen, Color{22, 26, 38});
    drawText(kPanelMargin, kPanelMargin, _mapNote, kNoteColor);
}

// A briefing step's page as the game shows it: a 184 x 144 box at the
// step's dialog slot (its place scaled from 640 x 480), the ~HEADING~
// centred along its top and the text wrapped to 160 x 108 below.
namespace {

// A briefing dialog drawn at an opacity (its fades, 0x548e00): what was
// under it kept as it's drawn, then the dialog blended over that.
struct BoxFade {
    Surface &screen;
    int x;
    int y;
    int w;
    int h;
    float alpha;
    std::vector<uint8_t> under;
    BoxFade(Surface &s, int x0, int y0, int w0, int h0, float a) : screen(s), x(x0), y(y0), w(w0), h(h0), alpha(a) {
        x = std::max(0, x), y = std::max(0, y);
        w = std::min(w, screen.w - x), h = std::min(h, screen.h - y);
        if (alpha >= 1 || w <= 0 || h <= 0)
            return;
        under.resize(size_t(w) * size_t(h) * 4);
        for (int r = 0; r < h; ++r)
            std::copy_n(screen.row(y + r) + x * 4, size_t(w) * 4, under.data() + size_t(r) * size_t(w) * 4);
    }
    ~BoxFade() {
        if (under.empty())
            return;
        for (int r = 0; r < h; ++r) {
            uint8_t *out = screen.row(y + r) + x * 4;
            const uint8_t *was = under.data() + size_t(r) * size_t(w) * 4;
            for (int i = 0; i < w * 4; ++i)
                out[i] = uint8_t(float(was[i]) + (float(out[i]) - float(was[i])) * alpha);
        }
    }
};

} // namespace

// The dialogs' opacity: faded in over 200 ms as the step starts (1.275 a
// millisecond), out over 500 ms once its clip and time are up (0.51), the
// step moving on after (0x4d8130); 0 hidden.
float MissionViewer::briefingBoxAlpha() const {
    float a = std::min(1.0f, float(_nowMs - _stepStartMs) / 200.0f);
    if (_stepDoneMs)
        a = std::min(a, std::max(0.0f, 1.0f - float(_nowMs - _stepDoneMs) / 500.0f));
    return a;
}

void MissionViewer::drawBriefingPage() {
    const BriefingStep &st = _script[size_t(_step)];
    int sx;
    int sy;
    int sw;
    int sh;
    if (!st.page || !briefingSlot(st.textSlot, sx, sy, sw, sh))
        return;
    const Page *page = nullptr;
    for (const Page &p : _pages)
        if (p.id == st.page)
            page = &p;
    if (!page)
        return;
    const char side = missionSides(_missions[size_t(_current)].shortName)[size_t(_side)];
    if (_uiSide != side) {
        _uiSide = side;
        _ui = GameUi{};
        _ui.load(_archives, side);
    }
    if (!_ui.loaded())
        return;
    auto sxw = [&](int v) { return v * _screen.w / 640; };
    auto syh = [&](int v) { return v * _screen.h / 480; };
    // (Its place scaled from 640 x 480, its size not: the game draws the
    // dialog at its own pixels, 184 x 144 whatever the screen, as the J6
    // recordings at 1024 x 768 show it.)
    const int x = sxw(sx);
    const int y = syh(sy);
    const int w = sw;
    const int h = sh;
    const float alpha = briefingBoxAlpha();
    if (alpha <= 0)
        return;
    const BoxFade fade(_screen, x, y, w, h, alpha);
    const int inset = 12;
    const int textW = 160;
    const int textH = 108;
    const int lh = _ui.smallHeight();
    // (The box is dialog 100 (0x534e40), its text a 256 x 256 GUI texture
    // cleared to palette index 16 each step (0x5351f0), a bar of index 3
    // over its top 10 rows (0x535220). Where the texture is 16-bit (565,
    // as on every recording's machine: 0x4e9c40 picks P8 only where the
    // device has it), the surface's fill (0x56c320 -> 0x615a40 -> 0x6171d0)
    // writes each index shifted up 8 bits as the pixel itself, no palette:
    // 16 -> 0x1000 = (16, 0, 0), 3 -> 0x0300 = (0, 97, 0), every race alike,
    // as the recordings show. The text is the font's own bitmap, near white,
    // its colour argument unused (0x617710).)
    _ui.drawPanel(_screen, x, y, w, h, "", -1, -1, true, Color{16, 0, 0});
    constexpr Color kBar{0, 97, 0};
    constexpr Color kText{205, 205, 200};
    int ty = y + 10;
    if (!page->heading.empty()) {
        constexpr int kBarH = 12;
        fillRect(_screen, x + inset + 1, ty, textW, kBarH, kBar);
        const int hw = _ui.smallWidth(page->heading);
        _ui.drawSmall(_screen, x + inset + 1 + std::max(0, (textW - hw) / 2), ty + std::max(0, (kBarH - lh) / 2),
                      page->heading, kText);
        ty += kBarH + 3;
    }
    const int bottom = ty + textH;
    for (const std::string &l : _ui.wrapSmall(page->text, textW)) {
        if (ty + lh > bottom)
            break;
        _ui.drawSmall(_screen, x + inset, ty, l, kText);
        ty += lh;
    }
}

// The scene dialog (STNW.exe's dialog 101, placed by the step's scene slot
// at 0x4d7cb5): the briefing's two views swap between the main screen and
// it (0x4d7d19). Over the scanner it shows the playfield; over the
// playfield and the other views, the scanner.
void MissionViewer::drawBriefingScene() {
    const BriefingStep &st = _script[size_t(_step)];
    int sx;
    int sy;
    int sw;
    int sh;
    if (!_hasMap || !st.sceneSlot || !briefingSlot(st.sceneSlot, sx, sy, sw, sh))
        return;
    const char side = missionSides(_missions[size_t(_current)].shortName)[size_t(_side)];
    if (_uiSide != side) {
        _uiSide = side;
        _ui = GameUi{};
        _ui.load(_archives, side);
    }
    // (Its place scaled from 640 x 480, its size the dialog's own pixels.)
    const int x = sx * _screen.w / 640;
    const int y = sy * _screen.h / 480;
    const int w = sw;
    const int h = sh;
    const float alpha = briefingBoxAlpha();
    if (alpha <= 0)
        return;
    const BoxFade fade(_screen, x, y, w, h, alpha);
    if (_ui.loaded())
        _ui.drawPanel(_screen, x, y, w, h, "");
    const int inset = 6;
    const Rect view{x + inset, y + inset, w - 2 * inset, h - 2 * inset};
    if (view.w <= 0 || view.h <= 0)
        return;
    if (st.view == BriefingView::kRelief) {
        if (_orbiting)
            drawSceneInset(view);
        else if (!_briefingGround.empty())
            drawSceneInset(view, _briefingGround);
    } else {
        drawTricorderMap(tricorderRelief(view, kTricorderTiles << _tricorderZoom));
    }
}

void MissionViewer::drawBriefing() {
    if (_flow == Flow::kBriefing && _running && !_playing)
        drawBriefingButtons();
    else
        _missionButton = _nextButton = {};
    if (_playing) {
        drawCombat();
        drawUnderHud();
        if (_interface)
            drawInterface();
        else
            _play.buttons.clear(), _play.panels.clear(); // (nothing of the interface to click)
        drawPlay();
        return;
    }
    if (_interface && !_running) {
        drawInterface();
        return;
    }
    if (!_briefing)
        return;
    drawBriefingTricorder();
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
        // The step's scene dialog and page in their boxes (none without a
        // slot), the buttons over them.
        drawBriefingScene();
        drawBriefingPage();
        if (_flow == Flow::kBriefing && !_playing)
            drawBriefingButtons();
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
        _map.setTitle(title(_mapTitle)); // (only when it changed)
}

void MissionViewer::stepScript() {
    if (!_run) {
        const MissionScript *script = findMissionScript(_missions[size_t(_current)].shortName, side());
        if (!script) {
            _soundStatus = "no script for this mission yet";
            updateTitle();
            return;
        }
        stopBriefing();
        _pageRun = std::make_unique<MissionRun>(*script, findMissionScript("generic", 'F'));
        _run = _pageRun.get();
        _walk = _run->walkthrough();
        _walkPos = 0;
        _log.clear();
        _logFaces.clear();
        _walkNote = "script loaded";
        _briefing = true;
        redraw();
        updateTitle();
        return;
    }
    if (_run->finished())
        return;
    std::vector<MissionRun::Output> out;
    ScriptEvent fired{"timer", {}};
    // The next event first lets time pass while it waits on the script's
    // timers (a handler for it a timer will arm).
    const bool waits = _walkPos < _walk.size() && _run->waitsOnTimers(_walk[_walkPos]) && _run->nextTimer() >= 0;
    if (_walkPos < _walk.size() && !waits) {
        const ScriptEvent &e = _walk[_walkPos++];
        _walkNote = "event " + std::to_string(_walkPos) + "/" + std::to_string(_walk.size()) + ": " + e.kind;
        for (const std::string &a : e.args)
            _walkNote += " " + a;
        fired = e;
        if (_sim) {
            // In play the simulation hears it, and does its part.
            _sim->fireScript(e);
            for (const MissionSim::Said &said : _sim->takeSaid())
                deliver(said.fired, said.out);
            redraw();
            updateTitle();
            return;
        }
        out = _run->fire(e);
        // The colony grows as the script builds (on the missions page only:
        // the game's own building is the player's), each building with its
        // clip.
        if (e.kind == "built" && !e.args.empty() && _colony) {
            if (_colony->add(e.args[0]))
                showColony();
            else
                _walkNote += " (not placed)";
        }
        if (e.kind == "built" && !e.args.empty())
            if (const std::string clip = finishedClip(e.args[0], side()); !clip.empty()) {
                speak(clip);
                _walkNote += " [" + clip + "]";
            }
    } else if (_run->nextTimer() >= 0) {
        _walkNote = "time passes (" + std::to_string(int(_run->nextTimer())) + " s)";
        if (_sim) {
            _sim->runTimers(_run->nextTimer());
            for (const MissionSim::Said &said : _sim->takeSaid())
                deliver(said.fired, said.out);
            redraw();
            updateTitle();
            return;
        }
        out = _run->advance(_run->nextTimer());
    } else {
        _walkNote = "nothing more scripted";
    }
    deliver(fired, out);
    redraw();
    updateTitle();
}

// What the script said: its messages to the log, its sounds, and the
// outcome in the note. As STNW.exe routes them (exe.md#sounds): a
// message's own clip on the officers' channel, cutting in (0x52eb2f); the
// game's announcement on the other: won or lost cutting in there
// (0x4df2xx), objective met and low power dropped while it's busy
// (0x4dee00). A message without a clip leaves both alone.
void MissionViewer::deliver(const ScriptEvent &fired, const std::vector<MissionRun::Output> &out) {
    if (_playing && !out.empty())
        _walkNote = fired.kind; // in play, the latest that said anything
    std::string voice;
    for (const MissionRun::Output &o : out)
        if (o.kind == MissionRun::Output::kMessage && !o.clip.empty())
            voice = o.clip;
    if (!voice.empty() && _mixer) {
        stopClip();
        if (auto sound = loadSound(voice))
            _clipHandle = _mixer->play(std::move(sound), audio::SoundType::kSpeech);
        else
            _soundStatus.clear(); // the game folder may not have Misc
        _walkNote += " [" + voice + "]";
    }
    if (const std::string said = announcementFor(fired, out, side()); !said.empty() && _mixer) {
        const bool ending = std::any_of(out.begin(), out.end(), [](const MissionRun::Output &o) {
            return o.kind == MissionRun::Output::kWon || o.kind == MissionRun::Output::kLost;
        });
        if (ending)
            _mixer->stop(_buildingClipHandle);
        if (ending || !_mixer->isPlaying(_buildingClipHandle)) {
            if (auto sound = loadSound(said))
                playOnChannel(*_mixer, _buildingClipHandle, std::move(sound));
            else
                _soundStatus.clear();
            _walkNote += " [" + said + "]";
        }
    }
    for (const MissionRun::Output &o : out) {
        if (o.kind == MissionRun::Output::kMessage) {
            _log.push_back({o.sender, o.text});
            _logFaces.resize(_log.size() - 1);
            _logFaces.push_back(o.face);
            // A new message: the panel opens on it.
            _play.commsShown = -1, _play.commsClosed = false;
        } else if (o.kind == MissionRun::Output::kWon || o.kind == MissionRun::Output::kLost) {
            _walkNote += o.kind == MissionRun::Output::kWon ? "; mission won" : "; mission lost";
            // In a mission's run, the debriefing follows.
            if (_flow == Flow::kPlaying) {
                _flow = Flow::kDebriefing;
                _flowWon = o.kind == MissionRun::Output::kWon;
                _flowStartMs = _nowMs;
                if (_flowWon)
                    recordWin();
                _dirty = true;
            }
        } else if (o.kind == MissionRun::Output::kFailing)
            _walkNote += "; mission failing";
        // (The AI's orders, stances, research and effects the simulation
        // has seen to.)
    }
    if (!out.empty())
        redraw();
}

void MissionViewer::stopScript() {
    if (!_run || _sim)
        return;
    _pageRun.reset();
    _run = nullptr;
    _walk.clear();
    _log.clear();
    _logFaces.clear();
    if (_mixer)
        _mixer->stop(_buildingClipHandle);
    startColony();
    redraw();
    updateTitle();
}

bool MissionViewer::mapInView() const {
    return _hasMap && !flowScreen() && (!_running || _stepOnMap);
}

char MissionViewer::side() const {
    if (_missions.empty())
        return 0;
    const std::vector<char> sides = missionSides(_missions[size_t(_current)].shortName);
    return size_t(_side) < sides.size() ? sides[size_t(_side)] : 0;
}

bool MissionViewer::canSave(std::string &why) const {
    if (!_playing || !_sim) {
        why = "Only a mission being played can be saved (G or F3 on the missions page).";
        return false;
    }
    if (_flow != Flow::kNone && _flow != Flow::kPlaying) {
        why = "The mission is over.";
        return false;
    }
    return true;
}

std::string MissionViewer::stateDescription() const {
    if (_missions.empty() || !_sim)
        return {};
    const Level &level = _missions[size_t(_current)];
    const int seconds = int(_sim->clock());
    char time[16];
    std::snprintf(time, sizeof time, "%d:%02d", seconds / 60, seconds % 60);
    const char s = side();
    const char *race = s == 'K' ? "Klingon" : s == 'R' ? "Romulan" : "Federation";
    return level.shortName + ": " + level.title + " (" + race + ", " + time + ")";
}

Error MissionViewer::syncState(save::Serializer &s) {
    // Which mission, as whom.
    std::string mission = _missions.empty() ? "" : _missions[size_t(_current)].shortName;
    int sideIndex = _side;
    bool cadet = cadetMode();
    bool flowed = _flow == Flow::kPlaying;
    // (The capacity it started from: a load restarts from it, as the
    // session's carried value then.)
    CarriedCapacity carryIn = _carryIn;
    s(mission)(sideIndex)(cadet)(flowed)(carryIn);
    if (!s.ok())
        return Error::fail("The save is damaged: " + s.error());
    if (s.loading()) {
        const auto it =
            std::find_if(_missions.begin(), _missions.end(), [&](const Level &l) { return l.shortName == mission; });
        if (it == _missions.end())
            return Error::fail("This game's mission list has no " + mission + ".");
        const int index = int(it - _missions.begin());
        if (sideIndex < 0 || size_t(sideIndex) >= missionSides(mission).size())
            return Error::fail("The save is damaged: no such side.");
        // The mission started afresh, as play starts it, then put back.
        if (_flow != Flow::kNone) {
            if (_flow == Flow::kBriefing)
                stopBriefing();
            _flow = Flow::kNone;
        }
        stopBriefing();
        _shown = true; // the page is up (activate() leaves it as it is)
        show(index);
        if (sideIndex != _side) {
            _side = sideIndex;
            loadSide();
        }
        if (!_hasMap)
            return Error::fail("The archives have no map for " + mission + ".");
        setCadetMode(cadet);
        _carried = carryIn;
        startPlay();
        stopClip(); // the opening's voice, already heard
        if (!_sim)
            return Error::fail("Couldn't start " + mission + ".");
    }
    _sim->syncState(s);
    s(_log)(_logFaces)(_play.commsShown)(_play.commsClosed)(_play.commandShown);
    s(_play.shownOthers)(_play.otherBuildings)(_play.unitVoices);
    _map.syncCamera(s);
    if (s.loading()) {
        if (!s.ok()) {
            // Whatever was read is dropped: the mission from its start.
            _flow = flowed ? Flow::kPlaying : Flow::kNone;
            restartPlay();
            return Error::fail("The save is damaged: " + s.error() + ". The mission starts over.");
        }
        _flow = flowed ? Flow::kPlaying : Flow::kNone;
        _flowWon = false;
        _lastTickMs = _nowMs;
        if (_effects)
            for (const ScriptEffects::Spark &sp : _effects->sparks()) {
                _meteorsHeard = std::max(_meteorsHeard, sp.serial); // (those falling keep quiet)
                _meteorsLanded.insert(sp.serial);
            }
        _play.quitAsked = _play.paused = false;
        _play.selectedBuilding = 0;
        _play.placing.clear();
        showColony();
        showUnits();
        _dirty = true;
        redraw();
        updateTitle();
    }
    return Error::success();
}

bool MissionViewer::restartPlay() {
    if (!_playing)
        return false;
    // From the capacity it started from (not what this play made of it).
    const CarriedCapacity in = _carryIn;
    stopPlay();
    _carried = in;
    startPlay();
    _flowWon = false;
    _dirty = true;
    return _playing;
}

} // namespace reluva::newworlds
