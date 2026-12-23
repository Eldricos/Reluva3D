// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/mission_ui.h"
#include "engines/newworlds/mission_surface.h"
#include "engines/newworlds/start_data.h"
#include "engines/newworlds/viewers.h"
#include "engines/newworlds/briefing_data.h"
#include "engines/newworlds/selection_sets.h"

#include "graphics/font.h"
#include "engines/newworlds/paths.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reluva::newworlds {

namespace {

constexpr float kEdgeRamp = 80, kEdgeTop = 6400; // edge scrolling, units a tick

const char* sideName(char side) {
    switch (side) {
    case 'K': return "the Klingons";
    case 'R': return "the Romulans";
    default: return "the Federation";
    }
}

} // namespace

MissionViewer::MissionViewer(System& sys, Surface& screen, const Archives& archives, std::vector<Level> levels,
                             audio::Mixer* mixer, const std::filesystem::path& gameDir)
    : sys_(sys), screen_(screen), archives_(archives), missions_(std::move(levels)), mixer_(mixer),
      map_(sys, screen, archives) {
    pageW_ = screen.w, pageH_ = screen.h;
    map_.setLevels(missions_);
    map_.setOverlay([this] { drawBriefing(); });
    map_.setTitleFilter([this](const std::string& mapTitle) {
        mapTitle_ = mapTitle;
        return title(mapTitle);
    });
    fonts_ = loadGameFonts(archives_);
    loadBriefingArt();
    textureFiles_ = listTextureFiles(archives_);
    for (const GameFont& f : fonts_)
        if (f.name == "fnt/fe8pt")
            font_ = &f;

    std::error_code ec;
    if (!gameDir.empty())
        for (std::filesystem::recursive_directory_iterator it(gameDir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string ext = fs::toLower(fs::toUtf8(it->path().extension()));
            if (it->is_regular_file(ec) && (ext == ".mp3" || ext == ".wav"))
                mediaFiles_.emplace(upperCase(fs::toUtf8(it->path().stem())), it->path());
        }

    // Without any of the missions' maps or text there's nothing to show.
    const bool any = std::any_of(missions_.begin(), missions_.end(), [&](const Level& l) {
        for (const auto& a : archives_) {
            for (const std::string& name : missionMapNames(l.shortName))
                if (a->find(name))
                    return true;
            for (char side : missionSides(l.shortName))
                if (const std::string table = missionTableName(l.shortName, side); !table.empty() && a->find(table))
                    return true;
        }
        return false;
    });
    if (!any)
        missions_.clear();
}

// The game's sun clock (0x844e32: +4 a tick, 0x52d406, from 0 as the
// program starts, never reset; the sun due south at 0, 45 degrees up,
// turning anticlockwise, one turn in 819 s: 0x52d4e3): the ticks of every
// briefing and mission world this run, counted as they go (a world new or
// loaded counts on from where the last left off).
int MissionViewer::sunTick(const World* world, int tick) {
    if (world != sunWorld_ || tick < sunLastTick_)
        sunWorld_ = world;
    else
        sunTicks_ += uint32_t(tick - sunLastTick_);
    sunLastTick_ = tick;
    return int(sunTicks_ & 0x3fff);
}

void MissionViewer::activate() {
    map_.forgetTitle(); // (another page's was up)
    if (!shown_) {
        shown_ = true;
        show(0);
        return;
    }
    if (hasMap_)
        map_.activate();
    if (music_)
        startMusic();
    redraw();
    updateTitle();
}

void MissionViewer::fitScreen() {
    // (A mission's run, its briefing too, at the game's own size: the
    // recordings show the briefings at GAMEXRES x GAMEYRES.)
    const bool big = (playing_ || flow_ != Flow::None) && playW_ > 0 && playH_ > 0;
    const int w = big ? playW_ : pageW_, h = big ? playH_ : pageH_;
    if (w <= 0 || h <= 0 || (screen_.w == w && screen_.h == h))
        return;
    screen_.create(w, h, PixelFormat::kRGBA32);
    map_.redraw();
    dirty_ = true;
}

void MissionViewer::deactivate() {
    stopClip();
    {
        const bool was = playing_;
        const Flow wasFlow = flow_;
        playing_ = false, flow_ = Flow::None; // (the page's size for the other viewers)
        fitScreen();
        playing_ = was, flow_ = wasFlow;
    }
    if (mixer_)
        mixer_->stop(musicHandle_), mixer_->stop(buildingClipHandle_);
    musicHandle_ = audio::kNoSound;
}

void MissionViewer::show(int index) {
    stopPlay();
    stopClip();
    soundStatus_.clear();
    current_ = index;
    side_ = 0;
    const Level& level = missions_[size_t(current_)];
    hasMap_ = false;
    mapName_.clear();
    mapNote_.clear();
    mapTitle_.clear();
    const std::vector<std::string> names = missionMapNames(level.shortName);
    for (size_t i = 0; i < names.size() && !hasMap_; ++i)
        if (map_.showMap(names[i])) {
            hasMap_ = true;
            mapName_ = names[i];
            if (!level.shortName.empty() && (level.shortName[0] == 'C' || level.shortName[0] == 'c'))
                mapNote_ = "the map its recording fits";
            else if (i > 0)
                mapNote_ = "mission 12's map, whose world the briefing names";
        }
    if (!hasMap_)
        mapNote_ = "no " + names[0] + " in these archives";
    else
        map_.setPlanet(missionPlanet(level.shortName));
    loadSide();
    if (music_)
        startMusic();
    redraw();
    updateTitle();
}

void MissionViewer::loadSide() {
    stopPlay();
    stopScript();
    stopBriefing();
    stopClip();
    page_ = clip_ = 0;
    pages_.clear();
    clips_.clear();
    status_.clear();
    const Level& level = missions_[size_t(current_)];
    const char side = this->side();
    tableName_ = missionTableName(level.shortName, side);

    table_ = StringTable{};
    StringTable& table = table_;
    if (tableName_.empty())
        status_ = "no briefing known for this mission";
    else {
        status_ = "no " + tableName_ + " in these archives";
        for (const auto& a : archives_)
            if (const CatEntry* e = a->find(tableName_)) {
                std::vector<uint8_t> data;
                if (Error err = a->read(*e, data))
                    status_ = err.message;
                else if (Error err2 = table.parse(data))
                    status_ = err2.message;
                else
                    status_.clear();
                break;
            }
    }
    // Pages in the table's order: a "~HEADING~" string each, and the plain
    // strings between them (the title and stardate first, the objectives
    // as listed in game last) run together.
    for (const StringTable::String& s : table.strings()) {
        const size_t close = s.text.size() > 1 && s.text[0] == '~' ? s.text.find('~', 1) : std::string::npos;
        if (close != std::string::npos) {
            std::string heading = s.text.substr(1, close - 1);
            std::replace(heading.begin(), heading.end(), '\t', ' ');
            pages_.push_back({std::move(heading), s.text.substr(close + 1), s.id});
            continue;
        }
        if (pages_.empty() || !pages_.back().heading.empty())
            pages_.push_back({{}, {}, s.id});
        Page& page = pages_.back();
        page.text += (page.text.empty() ? "" : "\n") + s.text;
    }

    for (const auto& [stem, path] : mediaFiles_)
        if (fs::toLower(fs::toUtf8(path.extension())) == ".mp3" && isMissionClip(stem, level.shortName, side))
            clips_.push_back(stem);
    std::sort(clips_.begin(), clips_.end(), clipBefore);
    script_ = briefingScript(level.shortName, side, table_, clips_);
    // Clips a step names from elsewhere in the game folder (the tutorials'
    // own, in MISC) join the mission's.
    for (const BriefingStep& st : script_)
        if (!st.clip.empty() && mediaFiles_.count(st.clip) &&
            std::find(clips_.begin(), clips_.end(), st.clip) == clips_.end())
            clips_.push_back(st.clip);
    loadStarSystem();
    startColony();
}

void MissionViewer::startColony() {
    colony_.reset();
    colonySite_ = {};
    if (hasMap_) {
        const Level& level = missions_[size_t(current_)];
        const char side = this->side();
        ColonyGround ground{map_.blocksWide(), map_.blocksHigh(),
                            [this](int bx, int by) { return map_.depositAt(bx, by); },
                            [this](int a, int b) { return map_.groundAt(a, b); },
                            [this](const std::string& model) { return map_.modelSize(model); }};
        // The colony the mission places (the executable's), its hub first;
        // else one round the site the recordings give.
        // (Each on its footprint's middle, as the game and the simulation
        // put it: MissionSim::placedColony. R8's hub stands half a tile
        // north-west of its record's spot, as a recording shows against
        // the ground.)
        std::vector<ColonyBuilding> placed = MissionSim::placedColony(level.shortName, side);
        if (!placed.empty() && placed[0].name == "colony-hub") {
            colonySite_ = {placed[0].a, placed[0].b, "the mission's own placements (exe.md)"};
            colony_ = std::make_unique<ColonyLayout>(side, std::move(ground));
            colony_->startWith(placed);
        } else {
            colonySite_ = colonySite(level.shortName, side);
            if (colonySite_.a >= 0) {
                colony_ = std::make_unique<ColonyLayout>(side, std::move(ground));
                if (!colony_->start(colonySite_.a, colonySite_.b))
                    colony_.reset();
            }
        }
    }
    showColony();
}

namespace {

// A building model's type scale (CombatType::scale): the first building
// type drawn with it (1 if none).
float buildingScale(const std::string& model) {
    static const std::map<std::string, float> kScales = [] {
        std::map<std::string, float> m;
        for (int id = 1; id < 400; ++id)
            if (const CombatType* t = combatType(id); t && t->building && *t->model && t->scale > 0)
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
    if (economy_)
        bee = beeModels(side()).construction;
    if (colony_ && colonyShown_)
        for (size_t i = 0; i < colony_->buildings().size(); ++i) {
            const ColonyBuilding& c = colony_->buildings()[i];
            // A destroyed one is left as its flattened wreck; a site
            // cancelled is gone (kept in the list, the progress shown by
            // its place in it).
            const int object = i < colonyObjects().size() ? colonyObjects()[i] : 0;
            // Where the simulation stands it: its record's spot snapped to
            // its footprint (placement.cpp snapped, as the game places it;
            // R8's hub half a tile north-west of its record, as a recording
            // shows against the ground).
            int a = c.a, b = c.b;
            if (const Unit* u = object > 0 && world_ ? world_->unit(object) : nullptr)
                a = int(std::lround(u->y / MapViewer::kBlockUnits * 8)), b = int(std::lround(u->x / MapViewer::kBlockUnits * 8));
            buildings.push_back({c.model, a, b, 0, object == -2 ? -1.0f : object < 0 ? 0.0f : 1.0f,
                                 object < 0 ? std::string() : bee, 0});
        }
    // The other sides' buildings (an AI colony's sites going up with its
    // construction bee), and the player's own the colony doesn't hold.
    shownBuildings_ = 0;
    play_.otherBuildings.clear();
    if (world_)
        for (const Unit& u : world_->units())
            if (drawnFromWorld(u)) {
                const std::string otherBee = u.built >= 1 ? std::string() : beeModels(u.side).construction;
                buildings.push_back({u.kind.model, int(std::lround(u.y / MapViewer::kBlockUnits * 8)),
                                     int(std::lround(u.x / MapViewer::kBlockUnits * 8)), 0, u.built, otherBee});
                buildings.back().scale = -objectScale(u.type, u.x, u.y); // (its own: kept below)
                play_.otherBuildings.push_back({u.id, u.built});
                ++shownBuildings_;
            }
    // A briefing's: the starting world's other buildings, every side's
    // (the player's own colony is the layout's, above).
    if (!world_ && briefingWorld_) {
        const std::vector<int>& ours = briefingWorld_->colonyObjects();
        const int me = briefingWorld_->playerSlot();
        for (const Unit& u : briefingWorld_->world().units())
            if (u.building && !u.kind.model.empty() && !(u.cloaked && u.slot != me) &&
                std::find(ours.begin(), ours.end(), u.id) == ours.end())
            {
                buildings.push_back({u.kind.model, int(std::lround(u.y / MapViewer::kBlockUnits * 8)),
                                     int(std::lround(u.x / MapViewer::kBlockUnits * 8)), 0, 1.0f, std::string(), 0});
                buildings.back().scale = -objectScale(u.type, u.x, u.y);
            }
    }
    // (A world object's scale its own, marked negative above; the colony's
    // by its model's type.)
    for (MapViewer::Building& b : buildings)
        b.scale = b.scale < 0 ? -b.scale : buildingScale(b.model);
    buildingsShown_ = buildings.size();
    map_.setBuildings(buildings);
    showProgress();
}

bool MissionViewer::hubPosition(float& x, float& y) const {
    if (!colony_ || colony_->buildings().empty())
        return false;
    const ColonyBuilding& hub = colony_->buildings()[0];
    x = float(hub.b) / 8 * MapViewer::kBlockUnits;
    y = float(hub.a) / 8 * MapViewer::kBlockUnits;
    // (In play, where the simulation stands it.)
    if (const Unit* u = !colonyObjects().empty() && colonyObjects()[0] > 0 && world_ ? world_->unit(colonyObjects()[0]) : nullptr)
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
    map_.setTricorderScheme(0);
    tricorderZoom_ = 1;
    tricorderView_ = 1;
    if (!hasMap_ || running_)
        return;
    const Level& level = missions_[size_t(current_)];
    // The colony as it starts (the mission's own, else round its site),
    // and the mission played on the shared simulation (mission_sim.h).
    colonyShown_ = true;
    startColony();
    ColonyMap ground{[this](int bx, int by) { return map_.depositAt(bx, by); },
                     [this](int bx, int by) { return map_.depositAmount(bx, by); }};
    carryIn_ = carried_;
    sim_ = std::make_unique<MissionSim>(level.shortName, side(), map_.terrain(), ground, map_.blocksWide(),
                                        map_.blocksHigh(),
                                        colony_ ? colony_->buildings() : std::vector<ColonyBuilding>{}, carryIn_);
    sim_->useModels(archives_);
    world_ = &sim_->world();
    economy_ = &sim_->economy();
    ai_ = &sim_->ai();
    fieldWork_ = &sim_->fieldWork();
    research_ = &sim_->research();
    effects_ = &sim_->effects();
    // (Meteors already falling, a savestate's, keep quiet.)
    meteorsHeard_ = 0;
    meteorsLanded_.clear();
    for (const ScriptEffects::Spark& sp : effects_->sparks()) {
        meteorsHeard_ = std::max(meteorsHeard_, sp.serial);
        meteorsLanded_.insert(sp.serial);
    }
    fog_ = &sim_->fog();
    pageRun_.reset();
    run_ = sim_->run();
    playerSlot_ = sim_->playerSlot();
    resetPlayUi();
    walk_.clear();
    // What the script said as the mission began.
    for (const MissionSim::Said& said : sim_->takeSaid())
        deliver(said.fired, said.out);
    float hx = map_.worldWidth() / 2, hy = map_.worldHeight() / 2;
    hubPosition(hx, hy);
    playing_ = true;
    map_.setPlayCamera(true);
    interface_ = true;
    ambientRng_.seed(kAmbientSeed);
    briefing_ = false;
    lastTickMs_ = nowMs_;
    play_.slideStartMs = nowMs_; // (the panels slide in from here)
    // The game's start (0x4de9d0): camera mode 2, the eye 15000 up (its
    // height in the world, not over the ground) looking 45 degrees down
    // towards north; a few ticks in, the jump to the side's hub (0x54dcf0,
    // 0x54dba0): the eye 12000 south of it, so the middle of the screen is
    // 3000 north of it on level ground, as a recording of R8 shows.
    constexpr float kStartEyeZ = 15000;
    map_.setView(MapViewer::View::Close);
    map_.jumpTo(hx, hy, kStartEyeZ);
    map_.setDistanceFog(true);
    // NEW WORLDS' first content: the level's last selection set with a
    // member (the HUD builder, 0x5292f4).
    if (world_) {
        auto members = [&](const std::string& label) {
            int n = 0;
            for (const Unit& u : world_->units())
                n += u.slot == playerSlot_ && u.label == label;
            return n;
        };
        const std::string set = startingSelectionSet(level.shortName, playerSlot_, members);
        if (!set.empty())
            for (const Unit& u : world_->units())
                if (u.slot == playerSlot_ && u.label == set)
                    play_.startSet.push_back(u.id);
    }
    showColony();
    showUnits();
    redraw();
    updateTitle();
}

const std::vector<int>& MissionViewer::colonyObjects() const {
    static const std::vector<int> kNone;
    return sim_ ? sim_->colonyObjects() : kNone;
}

const std::vector<int>& MissionViewer::structureIds() const {
    static const std::vector<int> kNone;
    return sim_ ? sim_->structureIds() : kNone;
}

const std::map<std::string, int>& MissionViewer::beesHoused() const {
    static const std::map<std::string, int> kNone;
    return sim_ ? sim_->beesHoused() : kNone;
}

// What play's panels show and what they're waiting on, as a mission
// starts: nothing open, picked or asked, so none of it outlives its play;
// the script's messages and note with it.
void MissionViewer::resetPlayUi() {
    play_ = PlayUi{};
    log_.clear();
    logFaces_.clear();
    walkNote_.clear();
}

void MissionViewer::stopPlay() {
    if (!playing_)
        return;
    playing_ = false;
    map_.setPlayCamera(false);
    map_.setPointer(-1, -1);
    // The capacity the player's colony has as the mission ends, won, lost
    // or left, is the next one's (the game never resets it), with what the
    // debriefing's scene adds: the mission's starting housing once more.
    if (economy_)
        carried_ = economy_->debriefed();
    map_.stopFollowing();
    if (mixer_)
        mixer_->stop(stingHandle_), mixer_->stop(buildingClipHandle_);
    world_ = nullptr, economy_ = nullptr, ai_ = nullptr, fieldWork_ = nullptr;
    research_ = nullptr, effects_ = nullptr, fog_ = nullptr, run_ = nullptr;
    sim_.reset();
    resetPlayUi();
    map_.setGhost({}, 0, 0, false);
    map_.setUnits({});
    map_.setDistanceFog(false);
    map_.unlock();
    // The mission's colony as it starts again, not the one played (the
    // player's buildings and the other sides', with no world behind them).
    startColony();
    redraw();
    updateTitle();
}

void MissionViewer::handleEvent(const Event& ev) {
    if (missions_.empty())
        return;
    // A mission's run: CONTINUE (or Return) after the report goes on to the
    // next mission, or plays a lost one again; Escape leaves it at any stage.
    if (flow_ != Flow::None) {
        const bool key = ev.type == EventType::kKeyDown;
        if (key && ev.key == key::kEscape && !(flow_ == Flow::Playing && playing_)) {
            endFlow();
            return;
        }
        if (flow_ == Flow::Report) {
            const bool onContinue = ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft &&
                                    continue_.contains(ev.mouseX, ev.mouseY);
            if (onContinue || (key && ev.key == key::kReturn))
                continueFlow();
            return;
        }
        if (flowScreen())
            return;
        // The briefing: MISSION starts play; NEXT, or Return, the next
        // scene (Return on the last starts play too).
        if (flow_ == Flow::Briefing && running_) {
            auto on = [&](const Rect& r) {
                return ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft && r.contains(ev.mouseX, ev.mouseY);
            };
            if (on(missionButton_) || (key && ev.key == key::kReturn && onLastStep())) {
                stopBriefing();
                return;
            }
            if ((on(nextButton_) || (key && ev.key == key::kReturn)) && !onLastStep()) {
                startStep(step_ + 1);
                return;
            }
        }
    }
    if (playing_ && playEvent(ev))
        return;
    // A run's briefing (or play) is its mission's, as whom it started:
    // the keys that pick another mission or side, or start another play,
    // wait until it's over.
    if (flow_ != Flow::None && ev.type == EventType::kKeyDown &&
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
        if (hasMap_)
            map_.handleEvent(ev);
        return;
    }
    const int n = int(missions_.size());
    const int sides = int(missionSides(missions_[size_t(current_)].shortName).size());
    switch (ev.key) {
    case key::kRight: show((current_ + 1) % n); return;
    case key::kLeft: show((current_ + n - 1) % n); return;
    case key::kDown:
    case key::kPageDown:
        if (page_ + 1 < int(pages_.size()))
            ++page_, briefing_ = true;
        break;
    case key::kUp:
    case key::kPageUp:
        if (page_ > 0)
            --page_, briefing_ = true;
        break;
    case 'b': briefing_ = !briefing_; break;
    case 'k': setCadetMode(!cadetMode()); break; // the next mission played
    case 'u': // the carried capacity back to a fresh session's
        if (!playing_)
            carried_ = {};
        break;
    case key::kReturn:
        if (running_)
            startStep(step_ + 1);
        else
            startBriefing();
        break;
    case key::kBackspace: stopBriefing(); break;
    case 'x': stepScript(); break;
    case 'z': stopScript(); break;
    case 'i': interface_ = !interface_; break;
    case 'c':
        colonyShown_ = !colonyShown_;
        showColony();
        break;
    case 'v':
        if (colony_ && !colony_->buildings().empty())
            map_.lookAt(colony_->buildings()[0].a, colony_->buildings()[0].b, true);
        break;
    case 'j':
        if (sides < 2)
            return;
        side_ = (side_ + 1) % sides;
        loadSide();
        break;
    case key::kSpace:
        if (clipPlaying())
            stopClip();
        else
            playClip(clip_);
        break;
    case 'n':
        if (!clips_.empty())
            playClip((clip_ + 1) % int(clips_.size()));
        break;
    case 'p':
        if (!clips_.empty())
            playClip((clip_ + int(clips_.size()) - 1) % int(clips_.size()));
        break;
    case 'm':
        music_ = !music_;
        soundStatus_.clear();
        if (music_)
            startMusic();
        else
            stopMusic();
        break;
    default:
        if (hasMap_)
            map_.handleEvent(ev);
        return;
    }
    redraw();
    updateTitle();
}

void MissionViewer::update(uint64_t nowMs) {
    if (missions_.empty())
        return;
    fitScreen();
    nowMs_ = nowMs;
    // The briefing moves on once its step's clip has ended and its time is
    // up (0x4d78e0): after its dialogs' 500 ms fade if it showed any, else
    // at once (0x4d8130). A recording of J6 Romulan with its sound bears it
    // out (the next clip 0.47-1.06 s after one with dialogs, 0.05-0.07 s
    // after one without); a J6 Federation one had about a second each,
    // its sound's own delays. In a mission's run the last scene stays up
    // until MISSION.
    const BriefingStep* cur = step_ >= 0 && size_t(step_) < script_.size() ? &script_[size_t(step_)] : nullptr;
    const uint64_t kStepGapMs = cur && ((cur->page && cur->textSlot) || cur->sceneSlot) ? 500 : 0;
    if (running_ && !stepDoneMs_ && (stepEndMs_ ? nowMs >= stepEndMs_ : !clipPlaying() && nowMs >= stepMinimumMs_))
        stepDoneMs_ = nowMs;
    if (running_ && stepDoneMs_ && nowMs >= stepDoneMs_ + kStepGapMs && !(flow_ == Flow::Briefing && onLastStep()))
        startStep(step_ + 1);
    // (Drawn afresh while its dialogs fade.)
    if (running_ && (nowMs - stepStartMs_ < 250 || (stepDoneMs_ && nowMs - stepDoneMs_ < 550)))
        dirty_ = true;
    // The briefing's world runs as the briefing plays (the game's briefing
    // is over its live world: F1's Taubat patrols drive their rounds past
    // F1013's camera, their AI's unnamed orders running from the start),
    // its units drawn where they are; the step's camera on its object as
    // it moves.
    if (running_ && briefing_ && !playing_ && briefingWorld_) {
        // (The followed ground units round their patrols' points, from
        // their step on: a scene's director sets its unit off as the step
        // naming it starts, 0x5b7190; till then it stands at its start.)
        for (auto& [scene, unit] : sceneUnits_)
            if (const BriefingScene* sc = briefingScene(scene);
                sc && sc->ways > 0 && (unit.second > 0 || script_[size_t(step_)].scene == scene))
                if (const Unit* u = briefingWorld_->world().unit(unit.first)) {
                    const int at = std::max(0, unit.second - 1) % sc->ways;
                    const float wx = float(sc->way[at][1]) / 8 * MapViewer::kBlockUnits;
                    const float wy = float(sc->way[at][0]) / 8 * MapViewer::kBlockUnits;
                    if (unit.second == 0)
                        unit.second = 1; // (set off: its first point next)
                    else if (std::hypot(u->x - wx, u->y - wy) < 400)
                        ++unit.second;
                    else if (!u->moving())
                        briefingWorld_->world().moveTo(unit.first, wx, wy);
                }
        if (briefingSimMs_ && nowMs > briefingSimMs_)
            briefingWorld_->advance(std::min(0.25, double(nowMs - briefingSimMs_) / 1000));
        briefingSimMs_ = nowMs;
        // (The sun's and the environment maps' clock: the game's one tick
        // counter, run on through the briefing and play, 0x52d406.)
        map_.setEnvironmentTick(sunTick(&briefingWorld_->world(), briefingWorld_->world().tick()), kSunAtZero);
        map_.setKnockedDown(briefingWorld_->world().knockedDown());
        if (stepOnMap_ && script_[size_t(step_)].scene < 0)
            map_.setUnits(briefingVehicles());
        if (orbiting_ && cameraUnit_ > 0)
            if (const Unit* u = briefingWorld_->world().unit(cameraUnit_)) {
                const float dx = u->x - orbitX_, dy = u->y - orbitY_;
                if (dx * dx + dy * dy > 1) {
                    orbitZ_ += map_.heightAt(u->x, u->y) - map_.heightAt(orbitX_, orbitY_);
                    orbitX_ = u->x, orbitY_ = u->y;
                    const float l = std::hypot(dx, dy);
                    orbitDirX_ = dx / l, orbitDirY_ = dy / l; // (its way, as it moves)
                }
            }
    } else
        briefingSimMs_ = 0;
    // A briefing scene's unit flies its path (from when the camera first
    // follows it), the camera with it.
    if (running_ && stepOnMap_ && script_[size_t(step_)].scene >= 0)
        flyScene(script_[size_t(step_)].scene, nowMs);
    // The galaxy and models turn slowly too.
    if (running_ && !stepOnMap_ &&
        (script_[size_t(step_)].view == BriefingView::Galaxy || script_[size_t(step_)].view == BriefingView::Model ||
         script_[size_t(step_)].view == BriefingView::StarSystem) &&
        nowMs - lastTurnMs_ >= 100) {
        lastTurnMs_ = nowMs;
        dirty_ = true;
    }
    // A ground step's camera circles its object; the other map views turn
    // slowly about their target.
    if (running_ && stepOnMap_ && orbiting_) {
        orbitCamera(nowMs);
    } else if (running_ && stepOnMap_ && nowMs - lastTurnMs_ >= 100) {
        map_.turn(float(nowMs - lastTurnMs_) * kBriefingTurn);
        lastTurnMs_ = nowMs;
    }
    // The mission's run (G): each stage after its time.
    {
        if (flowStartMs_ == kFlowUnstarted)
            flowStartMs_ = nowMs;
        const uint64_t since = nowMs - flowStartMs_;
        if (flow_ == Flow::Loading && since >= kLoadingMs) {
            if (!script_.empty()) {
                flow_ = Flow::Briefing;
                startBriefing();
            } else {
                flow_ = Flow::Starting;
                flowStartMs_ = nowMs;
            }
        } else if (flow_ == Flow::Starting && since >= kStartingMs) {
            flow_ = Flow::Playing;
            startPlay();
        } else if (flow_ == Flow::Debriefing && since >= kDebriefLogoMs) {
            flow_ = Flow::Report;
        }
        if (flowScreen())
            dirty_ = true;
    }
    if (playing_ && sim_ && flow_ != Flow::Debriefing && flow_ != Flow::Report) {
        const double dt = play_.paused || unfocused_ ? 0.0 : std::min(double(nowMs - lastTickMs_) / 1000.0, 0.25);
        lastTickMs_ = nowMs;
        // The mission moves on (mission_sim.h); the screen shows what it
        // did and what its script said. (Only a whole tick moves anything:
        // the map is drawn anew when what it shows changed, the panels
        // when the mission moved on.)
        const double clock = sim_->clock();
        sim_->advance(dt, [this] {
            noteBees();
            ambientTick();
        });
        const bool advanced = sim_->clock() != clock;
        // The pointer on the screen's outermost pixels scrolls the
        // isometric cameras that way, speeding up 80 a tick to 6400.
        edgeClock_ += dt * 20;
        for (; edgeClock_ >= 1; edgeClock_ -= 1) {
            const int ex = mouseX_ <= 0 ? -1 : mouseX_ >= screen_.w - 1 ? 1 : 0;
            const int ey = mouseY_ <= 0 ? 1 : mouseY_ >= screen_.h - 1 ? -1 : 0;
            if ((ex || ey) && map_.view() != MapViewer::View::FirstPerson && mouseSeen_) {
                edgeSpeed_ = std::min(kEdgeTop, edgeSpeed_ + kEdgeRamp);
                map_.pan(float(ex) * edgeSpeed_, float(ey) * edgeSpeed_);
            } else if ((ex || ey) && mouseSeen_ && play_.followed == 0) {
                // F1's free camera (exe.md#cameras): the side edges turn
                // it, the top and bottom raise and lower it.
                if (ex)
                    map_.gameKey(ex < 0 ? key::kKp0 + 4 : key::kKp0 + 6, mouseX_, mouseY_);
                if (ey && edgeTicks_++ % 4 == 0)
                    map_.gameKey(ey > 0 ? key::kKp0 + 7 : key::kKp0 + 1, mouseX_, mouseY_);
            } else {
                edgeSpeed_ = 0;
            }
        }
        // What the player sees of the other sides follows the fog.
        std::set<int> others;
        for (const Unit& u : world_->units())
            if (drawnFromWorld(u))
                others.insert(u.id);
        if (others != play_.shownOthers) {
            play_.shownOthers = std::move(others);
            showColony();
        }
        // What moves is drawn on its way between ticks (drawnAt; the bees
        // from where noteBees found them as the last tick began), so as
        // time passes; under the full-screen Tricorder only as ticks run.
        if (advanced || (dt > 0 && !play_.tricorderFull))
            showUnits();
        if (advanced)
            redraw();
        combatStep();
        showProgress();
        for (const MissionSim::Said& said : sim_->takeSaid())
            deliver(said.fired, said.out);
        for (const std::string& v : sim_->takeVoices())
            speak(v);
        // F1 following an object: the camera on it, till it's gone.
        if (map_.following()) {
            const Unit* f = world_->unit(play_.followed);
            if (!f || f->hp <= 0 || map_.view() != MapViewer::View::FirstPerson) {
                map_.stopFollowing();
            } else {
                const Pose at = drawnAt(*f);
                map_.follow(at.x, at.y, at.heading, f->kind.model);
            }
        }
        // A new selection: its first vehicle answers; MULTISELECTION starts
        // at its first page, nothing ticked.
        if (world_->selection() != play_.spokenSelection) {
            play_.spokenSelection = world_->selection();
            play_.multiTicked.clear();
            play_.multiPage = 0;
            if (!play_.spokenSelection.empty())
                unitSpeaks(play_.spokenSelection[0], 0);
        }
        updateGhost(); // the camera may have moved under the pointer
        if (economy_ && nowMs / 1000 != (nowMs - uint64_t(dt * 1000)) / 1000)
            redraw(), updateTitle(); // the panels' figures (and the title's), once a second
        // The Tricorder's blips blink; a menu item clicked flashes.
        if (nowMs / 500 != blinkPhase_ || nowMs - play_.menuFlash.second < 400)
            blinkPhase_ = nowMs / 500, redraw();
    }
    // The full-screen Tricorder covers the map: it isn't drawn under it.
    map_.holdScene(playing_ && play_.tricorderFull);
    if (mapInView())
        map_.update(nowMs);
    else if (dirty_ && flowScreen()) {
        drawFlow();
        dirty_ = false;
    } else if (dirty_) {
        if (running_)
            drawBackdrop(script_[size_t(step_)].view);
        else
            drawNoMap();
        drawBriefing();
        dirty_ = false;
    }
    // A clip ending changes the title.
    const bool playing = clipPlaying();
    if (playing != wasPlaying_)
        updateTitle();
    wasPlaying_ = playing;
}

// In play the map's scene changes mark it themselves (the units, the
// camera, the buildings): what play draws over it is all that's redrawn.
void MissionViewer::redraw() {
    if (mapInView() && playing_)
        map_.redrawOverlay();
    else if (mapInView())
        map_.redraw();
    else
        dirty_ = true;
}

int MissionViewer::measure(std::string_view text) const {
    return font_ ? font_->textWidth(text) : int(font::length(text)) * font::kAdvance;
}

int MissionViewer::lineHeight() const { return font_ ? font_->lineHeight : font::kLineHeight; }

void MissionViewer::drawText(int x, int y, std::string_view text, Color color) {
    if (font_)
        font_->drawText(screen_, x, y, text, color);
    else
        font::drawText(screen_, x, y, text, color);
}

void MissionViewer::drawNoMap() {
    fillScreen(screen_, Color{22, 26, 38});
    drawText(kPanelMargin, kPanelMargin, mapNote_, kNoteColor);
}

// A briefing step's page as the game shows it: a 184 x 144 box at the
// step's dialog slot (its place scaled from 640 x 480), the ~HEADING~
// centred along its top and the text wrapped to 160 x 108 below.
namespace {

// A briefing dialog drawn at an opacity (its fades, 0x548e00): what was
// under it kept as it's drawn, then the dialog blended over that.
struct BoxFade {
    Surface& screen;
    int x, y, w, h;
    float alpha;
    std::vector<uint8_t> under;
    BoxFade(Surface& s, int x0, int y0, int w0, int h0, float a) : screen(s), x(x0), y(y0), w(w0), h(h0), alpha(a) {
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
            uint8_t* out = screen.row(y + r) + x * 4;
            const uint8_t* was = under.data() + size_t(r) * size_t(w) * 4;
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
    float a = std::min(1.0f, float(nowMs_ - stepStartMs_) / 200.0f);
    if (stepDoneMs_)
        a = std::min(a, std::max(0.0f, 1.0f - float(nowMs_ - stepDoneMs_) / 500.0f));
    return a;
}

void MissionViewer::drawBriefingPage() {
    const BriefingStep& st = script_[size_t(step_)];
    int sx, sy, sw, sh;
    if (!st.page || !briefingSlot(st.textSlot, sx, sy, sw, sh))
        return;
    const Page* page = nullptr;
    for (const Page& p : pages_)
        if (p.id == st.page)
            page = &p;
    if (!page)
        return;
    const char side = missionSides(missions_[size_t(current_)].shortName)[size_t(side_)];
    if (uiSide_ != side) {
        uiSide_ = side;
        ui_ = GameUi{};
        ui_.load(archives_, side);
    }
    if (!ui_.loaded())
        return;
    auto sxw = [&](int v) { return v * screen_.w / 640; };
    auto syh = [&](int v) { return v * screen_.h / 480; };
    // (Its place scaled from 640 x 480, its size not: the game draws the
    // dialog at its own pixels, 184 x 144 whatever the screen, as the J6
    // recordings at 1024 x 768 show it.)
    const int x = sxw(sx), y = syh(sy), w = sw, h = sh;
    const float alpha = briefingBoxAlpha();
    if (alpha <= 0)
        return;
    const BoxFade fade(screen_, x, y, w, h, alpha);
    const int inset = 12, textW = 160, textH = 108, lh = ui_.smallHeight();
    // (The box is dialog 100 (0x534e40), its text a 256 x 256 GUI texture
    // cleared to palette index 16 each step (0x5351f0), a bar of index 3
    // over its top 10 rows (0x535220). Where the texture is 16-bit (565,
    // as on every recording's machine: 0x4e9c40 picks P8 only where the
    // device has it), the surface's fill (0x56c320 -> 0x615a40 -> 0x6171d0)
    // writes each index shifted up 8 bits as the pixel itself, no palette:
    // 16 -> 0x1000 = (16, 0, 0), 3 -> 0x0300 = (0, 97, 0), every race alike,
    // as the recordings show. The text is the font's own bitmap, near white,
    // its colour argument unused (0x617710).)
    ui_.drawPanel(screen_, x, y, w, h, "", -1, -1, true, Color{16, 0, 0});
    constexpr Color kBar{0, 97, 0}, kText{205, 205, 200};
    int ty = y + 10;
    if (!page->heading.empty()) {
        constexpr int kBarH = 12;
        fillRect(screen_, x + inset + 1, ty, textW, kBarH, kBar);
        const int hw = ui_.smallWidth(page->heading);
        ui_.drawSmall(screen_, x + inset + 1 + std::max(0, (textW - hw) / 2), ty + std::max(0, (kBarH - lh) / 2),
                      page->heading, kText);
        ty += kBarH + 3;
    }
    const int bottom = ty + textH;
    for (const std::string& l : ui_.wrapSmall(page->text, textW)) {
        if (ty + lh > bottom)
            break;
        ui_.drawSmall(screen_, x + inset, ty, l, kText);
        ty += lh;
    }
}

// The scene dialog (STNW.exe's dialog 101, placed by the step's scene slot
// at 0x4d7cb5): the briefing's two views swap between the main screen and
// it (0x4d7d19). Over the scanner it shows the playfield; over the
// playfield and the other views, the scanner.
void MissionViewer::drawBriefingScene() {
    const BriefingStep& st = script_[size_t(step_)];
    int sx, sy, sw, sh;
    if (!hasMap_ || !st.sceneSlot || !briefingSlot(st.sceneSlot, sx, sy, sw, sh))
        return;
    const char side = missionSides(missions_[size_t(current_)].shortName)[size_t(side_)];
    if (uiSide_ != side) {
        uiSide_ = side;
        ui_ = GameUi{};
        ui_.load(archives_, side);
    }
    // (Its place scaled from 640 x 480, its size the dialog's own pixels.)
    const int x = sx * screen_.w / 640, y = sy * screen_.h / 480, w = sw, h = sh;
    const float alpha = briefingBoxAlpha();
    if (alpha <= 0)
        return;
    const BoxFade fade(screen_, x, y, w, h, alpha);
    if (ui_.loaded())
        ui_.drawPanel(screen_, x, y, w, h, "");
    const int inset = 6;
    const Rect view{x + inset, y + inset, w - 2 * inset, h - 2 * inset};
    if (view.w <= 0 || view.h <= 0)
        return;
    if (st.view == BriefingView::Relief) {
        if (orbiting_)
            drawSceneInset(view);
        else if (!briefingGround_.empty())
            drawSceneInset(view, briefingGround_);
    } else {
        drawTricorderMap(tricorderRelief(view, kTricorderTiles << tricorderZoom_));
    }
}

void MissionViewer::drawBriefing() {
    if (flow_ == Flow::Briefing && running_ && !playing_)
        drawBriefingButtons();
    else
        missionButton_ = nextButton_ = {};
    if (playing_) {
        drawCombat();
        drawUnderHud();
        if (interface_)
            drawInterface();
        else
            play_.buttons.clear(), play_.panels.clear(); // (nothing of the interface to click)
        drawPlay();
        return;
    }
    if (interface_ && !running_) {
        drawInterface();
        return;
    }
    if (!briefing_)
        return;
    drawBriefingTricorder();
    // Lay the page out in lines, word-wrapped to the panel.
    struct Line {
        std::string text;
        Color color;
    };
    std::vector<Line> lines;
    const int width = screen_.w - 4 * kPanelMargin;
    auto wrap = [&](const std::string& text, Color color) {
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
    if (run_ && !running_) {
        // The mission's objectives, then its latest messages.
        wrap("OBJECTIVES", kHeadingColor);
        const MissionScript* script = findMissionScript(missions_[size_t(current_)].shortName, side());
        for (const MissionScript::Objective& o : script->objectives) {
            const MissionRun::State st = run_->objectiveState(o.id);
            if (st == MissionRun::State::Hidden)
                continue;
            const std::string* text = table_.find(o.id);
            wrap(std::string(st == MissionRun::State::Complete ? "[done] " : "[    ] ") +
                     (text ? *text : "objective " + std::to_string(o.id)),
                 st == MissionRun::State::Complete ? kNoteColor : kTextColor);
        }
        if (!log_.empty())
            wrap("COMMUNICATIONS " + std::to_string(log_.size()), kHeadingColor);
        for (size_t i = log_.size() > 4 ? log_.size() - 4 : 0; i < log_.size(); ++i)
            wrap(log_[i].first + ": " + log_[i].second, kTextColor);
        lines.push_back({walkNote_ + " (X: next; Z: stop)", kNoteColor});
    } else if (running_) {
        // The step's scene dialog and page in their boxes (none without a
        // slot), the buttons over them.
        drawBriefingScene();
        drawBriefingPage();
        if (flow_ == Flow::Briefing && !playing_)
            drawBriefingButtons();
        if (flow_ != Flow::Briefing)
            lines.push_back({"briefing " + std::to_string(step_ + 1) + "/" + std::to_string(script_.size()) +
                                 " (Enter: next; Backspace: stop)",
                             kNoteColor});
    } else if (!status_.empty())
        wrap(status_, kNoteColor);
    else if (!pages_.empty()) {
        const Page& page = pages_[size_t(page_)];
        if (!page.heading.empty())
            wrap(page.heading, kHeadingColor);
        wrap(page.text, kTextColor);
        lines.push_back({"page " + std::to_string(page_ + 1) + "/" + std::to_string(pages_.size()) +
                             " (Up/Down; B hides)",
                         kNoteColor});
    }
    if (lines.empty())
        return;

    // A dark panel along the bottom, as tall as the page (or the screen).
    const int lh = lineHeight();
    const int maxLines = std::max(1, (screen_.h - 4 * kPanelMargin) / lh);
    if (int(lines.size()) > maxLines) {
        lines.resize(size_t(maxLines));
        lines.back() = {"...", kNoteColor};
    }
    const int height = int(lines.size()) * lh + 2 * kPanelMargin;
    const int top = screen_.h - kPanelMargin - height;
    dimRect(screen_, kPanelMargin, top, screen_.w - 2 * kPanelMargin, screen_.h - kPanelMargin - top, Color{8, 12, 28});
    for (size_t i = 0; i < lines.size(); ++i)
        drawText(2 * kPanelMargin, top + kPanelMargin + int(i) * lh, lines[i].text, lines[i].color);
}

std::string MissionViewer::title(const std::string& mapTitle) const {
    if (missions_.empty())
        return {};
    const Level& level = missions_[size_t(current_)];
    const std::vector<char> sides = missionSides(level.shortName);
    std::string t = "New Worlds missions " + std::to_string(current_ + 1) + "/" + std::to_string(missions_.size()) +
                    ": " + level.shortName + " \"" + level.title + "\", " + std::to_string(level.maxPlayers) +
                    (level.maxPlayers == 1 ? " player" : " players") + (level.commentedOut ? " (not listed)" : "");
    if (sides.size() > 1)
        t += std::string(", as ") + sideName(side()) + " (J: side)";
    if (!levelReached(progress_, missions_, level.shortName, side()))
        t += " (not reached yet: game.ini)";
    t += cadetMode() ? "; Cadet mode (K)" : "";
    if (!(carried_ == CarriedCapacity{}))
        t += "; capacity carried " + std::to_string(carried_.capacity) +
             (carried_.bank ? " (+" + std::to_string(carried_.bank) + " banked)" : "") + " (U: 50)";
    t += hasMap_ ? "; " + mapName_ : "";
    if (!mapNote_.empty())
        t += " (" + mapNote_ + ")";
    if (clips_.empty())
        t += "; no voice clips";
    else {
        t += "; voice " + std::to_string(clip_ + 1) + "/" + std::to_string(clips_.size()) + " " + clips_[size_t(clip_)];
        t += clipPlaying() ? " [playing]" : " (Space: play)";
    }
    if (colony_)
        t += "; colony at " + std::to_string(colonySite_.a) + ":" + std::to_string(colonySite_.b) + " (" +
             colonySite_.source + "), " + std::to_string(colony_->buildings().size()) + " building" +
             (colony_->buildings().size() == 1 ? "" : "s") + (colonyShown_ ? "" : ", hidden (C)");
    else if (hasMap_)
        t += "; no colony site known";
    if (playing_ && world_)
        t += "; playing: " + std::to_string(world_->selection().size()) + " selected (F1-F3: cameras, Escape: leave)";
    if (playing_ && economy_)
        t += "; power " + std::to_string(int(economy_->powerSupply())) + "/" +
             std::to_string(int(economy_->powerDemand())) + " (B: build)";
    if (run_)
        t += "; script: " + walkNote_;
    if (running_)
        t += "; briefing step " + std::to_string(step_ + 1) + "/" + std::to_string(script_.size()) +
             (hasRecordedBriefing(level.shortName, side()) ? "" : " (by the general rule)");
    if (music_ && !musicName_.empty())
        t += " [music " + musicName_ + "]";
    if (!soundStatus_.empty())
        t += " [" + soundStatus_ + "]";
    // Then the map's own details: its archive, size and view settings.
    if (const size_t p = mapTitle.find(" ("); hasMap_ && p != std::string::npos)
        t += mapTitle.substr(p);
    return t;
}

void MissionViewer::updateTitle() {
    if (!missions_.empty())
        map_.setTitle(title(mapTitle_)); // (only when it changed)
}

void MissionViewer::stepScript() {
    if (!run_) {
        const MissionScript* script = findMissionScript(missions_[size_t(current_)].shortName, side());
        if (!script) {
            soundStatus_ = "no script for this mission yet";
            updateTitle();
            return;
        }
        stopBriefing();
        pageRun_ = std::make_unique<MissionRun>(*script, findMissionScript("generic", 'F'));
        run_ = pageRun_.get();
        walk_ = run_->walkthrough();
        walkPos_ = 0;
        log_.clear();
        logFaces_.clear();
        walkNote_ = "script loaded";
        briefing_ = true;
        redraw();
        updateTitle();
        return;
    }
    if (run_->finished())
        return;
    std::vector<MissionRun::Output> out;
    ScriptEvent fired{"timer", {}};
    // The next event first lets time pass while it waits on the script's
    // timers (a handler for it a timer will arm).
    const bool waits = walkPos_ < walk_.size() && run_->waitsOnTimers(walk_[walkPos_]) && run_->nextTimer() >= 0;
    if (walkPos_ < walk_.size() && !waits) {
        const ScriptEvent& e = walk_[walkPos_++];
        walkNote_ = "event " + std::to_string(walkPos_) + "/" + std::to_string(walk_.size()) + ": " + e.kind;
        for (const std::string& a : e.args)
            walkNote_ += " " + a;
        fired = e;
        if (sim_) {
            // In play the simulation hears it, and does its part.
            sim_->fireScript(e);
            for (const MissionSim::Said& said : sim_->takeSaid())
                deliver(said.fired, said.out);
            redraw();
            updateTitle();
            return;
        }
        out = run_->fire(e);
        // The colony grows as the script builds (on the missions page only:
        // the game's own building is the player's), each building with its
        // clip.
        if (e.kind == "built" && !e.args.empty() && colony_) {
            if (colony_->add(e.args[0]))
                showColony();
            else
                walkNote_ += " (not placed)";
        }
        if (e.kind == "built" && !e.args.empty())
            if (const std::string clip = finishedClip(e.args[0], side()); !clip.empty()) {
                speak(clip);
                walkNote_ += " [" + clip + "]";
            }
    } else if (run_->nextTimer() >= 0) {
        walkNote_ = "time passes (" + std::to_string(int(run_->nextTimer())) + " s)";
        if (sim_) {
            sim_->runTimers(run_->nextTimer());
            for (const MissionSim::Said& said : sim_->takeSaid())
                deliver(said.fired, said.out);
            redraw();
            updateTitle();
            return;
        }
        out = run_->advance(run_->nextTimer());
    } else {
        walkNote_ = "nothing more scripted";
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
void MissionViewer::deliver(const ScriptEvent& fired, const std::vector<MissionRun::Output>& out) {
    if (playing_ && !out.empty())
        walkNote_ = fired.kind; // in play, the latest that said anything
    std::string voice;
    for (const MissionRun::Output& o : out)
        if (o.kind == MissionRun::Output::Message && !o.clip.empty())
            voice = o.clip;
    if (!voice.empty() && mixer_) {
        stopClip();
        if (auto sound = loadSound(voice))
            clipHandle_ = mixer_->play(std::move(sound), audio::SoundType::kSpeech);
        else
            soundStatus_.clear(); // the game folder may not have Misc
        walkNote_ += " [" + voice + "]";
    }
    if (const std::string said = announcementFor(fired, out, side()); !said.empty() && mixer_) {
        const bool ending = std::any_of(out.begin(), out.end(), [](const MissionRun::Output& o) {
            return o.kind == MissionRun::Output::Won || o.kind == MissionRun::Output::Lost;
        });
        if (ending)
            mixer_->stop(buildingClipHandle_);
        if (ending || !mixer_->isPlaying(buildingClipHandle_)) {
            if (auto sound = loadSound(said))
                playOnChannel(*mixer_, buildingClipHandle_, std::move(sound));
            else
                soundStatus_.clear();
            walkNote_ += " [" + said + "]";
        }
    }
    for (const MissionRun::Output& o : out) {
        if (o.kind == MissionRun::Output::Message) {
            log_.push_back({o.sender, o.text});
            logFaces_.resize(log_.size() - 1);
            logFaces_.push_back(o.face);
            // A new message: the panel opens on it.
            play_.commsShown = -1, play_.commsClosed = false;
        }
        else if (o.kind == MissionRun::Output::Won || o.kind == MissionRun::Output::Lost) {
            walkNote_ += o.kind == MissionRun::Output::Won ? "; mission won" : "; mission lost";
            // In a mission's run, the debriefing follows.
            if (flow_ == Flow::Playing) {
                flow_ = Flow::Debriefing;
                flowWon_ = o.kind == MissionRun::Output::Won;
                flowStartMs_ = nowMs_;
                if (flowWon_)
                    recordWin();
                dirty_ = true;
            }
        }
        else if (o.kind == MissionRun::Output::Failing)
            walkNote_ += "; mission failing";
        // (The AI's orders, postures, research and effects the simulation
        // has seen to.)
    }
    if (!out.empty())
        redraw();
}

void MissionViewer::stopScript() {
    if (!run_ || sim_)
        return;
    pageRun_.reset();
    run_ = nullptr;
    walk_.clear();
    log_.clear();
    logFaces_.clear();
    if (mixer_)
        mixer_->stop(buildingClipHandle_);
    startColony();
    redraw();
    updateTitle();
}

bool MissionViewer::mapInView() const { return hasMap_ && !flowScreen() && (!running_ || stepOnMap_); }

char MissionViewer::side() const {
    if (missions_.empty())
        return 0;
    const std::vector<char> sides = missionSides(missions_[size_t(current_)].shortName);
    return size_t(side_) < sides.size() ? sides[size_t(side_)] : 0;
}

bool MissionViewer::canSave(std::string& why) const {
    if (!playing_ || !sim_) {
        why = "Only a mission being played can be saved (G or F3 on the missions page).";
        return false;
    }
    if (flow_ != Flow::None && flow_ != Flow::Playing) {
        why = "The mission is over.";
        return false;
    }
    return true;
}

std::string MissionViewer::stateDescription() const {
    if (missions_.empty() || !sim_)
        return {};
    const Level& level = missions_[size_t(current_)];
    const int seconds = int(sim_->clock());
    char time[16];
    std::snprintf(time, sizeof time, "%d:%02d", seconds / 60, seconds % 60);
    const char s = side();
    const char* race = s == 'K' ? "Klingon" : s == 'R' ? "Romulan" : "Federation";
    return level.shortName + ": " + level.title + " (" + race + ", " + time + ")";
}

Error MissionViewer::syncState(save::Serializer& s) {
    // Which mission, as whom.
    std::string mission = missions_.empty() ? "" : missions_[size_t(current_)].shortName;
    int sideIndex = side_;
    bool cadet = cadetMode(), flowed = flow_ == Flow::Playing;
    // (The capacity it started from: a load restarts from it, as the
    // session's carried value then.)
    CarriedCapacity carryIn = carryIn_;
    s(mission)(sideIndex)(cadet)(flowed)(carryIn);
    if (!s.ok())
        return Error::fail("The save is damaged: " + s.error());
    if (s.loading()) {
        const auto it = std::find_if(missions_.begin(), missions_.end(),
                                     [&](const Level& l) { return l.shortName == mission; });
        if (it == missions_.end())
            return Error::fail("This game's mission list has no " + mission + ".");
        const int index = int(it - missions_.begin());
        if (sideIndex < 0 || size_t(sideIndex) >= missionSides(mission).size())
            return Error::fail("The save is damaged: no such side.");
        // The mission started afresh, as play starts it, then put back.
        if (flow_ != Flow::None) {
            if (flow_ == Flow::Briefing)
                stopBriefing();
            flow_ = Flow::None;
        }
        stopBriefing();
        shown_ = true; // the page is up (activate() leaves it as it is)
        show(index);
        if (sideIndex != side_) {
            side_ = sideIndex;
            loadSide();
        }
        if (!hasMap_)
            return Error::fail("The archives have no map for " + mission + ".");
        setCadetMode(cadet);
        carried_ = carryIn;
        startPlay();
        stopClip(); // the opening's voice, already heard
        if (!sim_)
            return Error::fail("Couldn't start " + mission + ".");
    }
    sim_->syncState(s);
    s(log_)(logFaces_)(play_.commsShown)(play_.commsClosed)(play_.commandShown);
    s(play_.shownOthers)(play_.otherBuildings)(play_.unitVoices);
    map_.syncCamera(s);
    if (s.loading()) {
        if (!s.ok()) {
            // Whatever was read is dropped: the mission from its start.
            flow_ = flowed ? Flow::Playing : Flow::None;
            restartPlay();
            return Error::fail("The save is damaged: " + s.error() + ". The mission starts over.");
        }
        flow_ = flowed ? Flow::Playing : Flow::None;
        flowWon_ = false;
        lastTickMs_ = nowMs_;
        if (effects_)
            for (const ScriptEffects::Spark& sp : effects_->sparks()) {
                meteorsHeard_ = std::max(meteorsHeard_, sp.serial); // (those falling keep quiet)
                meteorsLanded_.insert(sp.serial);
            }
        play_.quitAsked = play_.paused = false;
        play_.selectedBuilding = 0;
        play_.placing.clear();
        showColony();
        showUnits();
        dirty_ = true;
        redraw();
        updateTitle();
    }
    return Error::success();
}

bool MissionViewer::restartPlay() {
    if (!playing_)
        return false;
    // From the capacity it started from (not what this play made of it).
    const CarriedCapacity in = carryIn_;
    stopPlay();
    carried_ = in;
    startPlay();
    flowWon_ = false;
    dirty_ = true;
    return playing_;
}

} // namespace reluva::newworlds
