// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/game/world.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/render/world_view.h"
#include "engines/newworlds/ui/cursors.h"
#include "engines/newworlds/ui/game_folder.h"
#include "engines/newworlds/ui/game_ui.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::newworlds {

/**
 * A mission as the game runs it: its briefing, play (the simulation,
 * mission_sim.h, with its world drawn, its panels, controls, voices and
 * music) and report, the next missions chained after a win; the levels
 * level.dat lists, the campaign's progress kept in game.ini.
 *
 * Its parts: mission.cpp the mission shown, play's start and its
 * savestates; mission_play.cpp play's world drawn (units, combat,
 * buildings going up); mission_input.cpp play's controls; mission_hud.cpp
 * play's panels; mission_briefing.cpp the briefing; mission_flow.cpp the
 * run; mission_audio.cpp the voices, sounds and music. The data viewer's
 * missions page (pages/) is one with its own keys.
 */
class Mission {
public:
    Mission(System &sys, Surface &screen, const Archives &archives, std::vector<Level> levels, audio::Mixer *mixer,
            const std::filesystem::path &gameDir);
    virtual ~Mission() = default;
    // The game's game.ini, which keeps the campaign's progress
    // (campaign.h): read now, and updated after each win (in the saves
    // folder, game_folder.h). Without it, nothing is saved and every level
    // counts as reached.
    void setProgressFile(const GameIni &gameIni);
    // While a mission is played the screen is this size (game.ini's
    // GAMEXRES and GAMEYRES, campaign.h parseResolution), its run's
    // briefing too; else it keeps the size it had when this was made.
    // 0: that size throughout.
    void setPlayResolution(int width, int height) { _playW = width, _playH = height; }
    size_t count() const { return _missions.size(); }
    // Stops the sound (back to the front end, a movie over it).
    void deactivate();
    // The run's and play's keys and clicks: false where it used none.
    bool handleEvent(const Event &ev);
    void update(uint64_t nowMs);
    // Playing: Tab and Escape are the game's, not the data viewer's.
    bool playing() const { return _playing; }
    // A run under way, at any stage: the keys are the run's too.
    bool inRun() const { return _flow != Flow::kNone; }
    // Play's own keys and clicks taken: playing, not on a run's screens
    // round it (its loading, debriefing, report).
    bool inPlay() const { return _playing && !flowScreen(); }
    // Whether the window losing the focus freezes play, as the game does
    // (on at first); the game's player leaves that to the system's pause
    // on losing the focus, which the player may turn off.
    void setFocusFreeze(bool on) { _focusFreeze = on; }
    // The game's cursor for the pointer where it is: what a click there
    // would do (docs/engines/newworlds/systems/interface.md#mouse-cursors).
    CursorKind cursorKind() const;
    // A run of the level as the side ('F', 'K', 'R'), from the front end's
    // Play: its briefing, play and report, the next levels chained, until
    // inRun() turns false. False, doing nothing, for a level not listed.
    bool startRun(std::string_view shortName, char side, bool cadet);
    // The music's volume, the front end's slider (0-127; 80 at start).
    void setMusicVolume(int level);
    // The side the mission is shown as ('F', 'K', 'R'; 0 with no missions).
    char side() const;
    // Savestates (docs/engines/newworlds/systems/saves.md#savestates): a mission being played can be
    // saved (`why` says why not); loading one starts its mission and puts
    // the play back as it was.
    bool canSave(std::string &why) const;
    std::string stateDescription() const;
    Error syncState(save::Serializer &s);
    // The mission being played from its start again (a load that failed
    // after it began putting the play back); false, doing nothing, if none
    // is.
    bool restartPlay();
    // A race's campaign just won (its last mission's report closed): the
    // side, once ('F', 'K', 'R'; 0 none), for its movie.
    char takeCampaignWon() {
        const char s = _campaignWon;
        _campaignWon = 0;
        return s;
    }
    // For tests and tools: the missions in level.dat's order, the one
    // shown, play's pause and quit box, and its random picks (the units'
    // voices) seeded.
    const Level &mission(size_t i) const { return _missions[i]; }
    int shown() const { return _current; }
    bool paused() const { return _play.paused; }
    bool quitAsked() const { return _play.quitAsked; }
    void seed(uint32_t s) { _rng.seed(s); }
    // For the briefing shots (reluva-tool briefing-shots): whether a run's
    // briefing is showing, the step it's on, and its steps.
    bool inBriefing() const { return _flow == Flow::kBriefing; }
    bool runOver() const { return _flow == Flow::kNone || _flow == Flow::kPlaying || _flow == Flow::kStarting; }
    int briefingStep() const { return _step; }
    const std::vector<BriefingStep> &briefingSteps() const { return _script; }

protected:
    // What a data viewer's page over the mission adds (pages/): its
    // window title, its notes under a briefing, and what it does as a
    // mission is shown. The game has none of them.
    virtual void updateTitle() {}
    virtual void drawNotes() {}
    virtual void missionShown() {}

    // The screen at the play size while playing, else the size it was made.
    void fitScreen();
    int _playW = 0;
    int _playH = 0;
    int _pageW = 0;
    int _pageH = 0;
    char _campaignWon = 0;
    struct Page {
        std::string heading; // without the ~s; empty for the title page
        std::string text;
        uint32_t id = 0; // the string's (the first one's, for plain strings run together)
    };
    // A rectangle on the screen, drawn and clicked.
    struct Rect {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    };

    // --- The mission shown (mission.cpp) -------------------------------------
    void show(int index);
    void loadSide(); // the briefing and clips for the mission's current side
    void drawBriefing();
    void drawNoMap();
    void redraw();
    // The script's walkthrough a step on: the next scripted event, in play
    // the simulation's, else the script's own run (stopScript drops it).
    void stepScript();
    void startColony(); // the hub alone, for the mission's side
    // Play: the game's controls over the map.
    void startPlay();
    void stopPlay();
    void resetPlayUi(); // play's panels closed and its picks dropped (both of the above)
    bool hubPosition(float &x, float &y) const;
    void deliver(const ScriptEvent &fired, const std::vector<MissionRun::Output> &out);
    void showColony(); // hands the colony's buildings to the map
    void stopScript();
    bool mapInView() const; // the map is drawn (not a briefing backdrop)
    // Text in the briefing's font: the game's fe8pt if there, else Reluva's.
    int measure(std::string_view text) const;
    int lineHeight() const;
    void drawText(int x, int y, std::string_view text, Color color);

    // --- Play's world drawn (mission_play.cpp) -------------------------------
    void showUnits();
    // Building in play (B): the menu's types for the side, the hologram
    // under the pointer, placing it, and its construction drawn.
    std::vector<const BuildingType *> buildMenu() const;
    std::vector<const BuildingType *> upgradesOffered() const; // for the buildings' upgrade pages
    std::vector<const VehicleType *> vehicleMenu() const;      // the yards' offer, in the game's order
    void choose(const BuildingType &t);
    void updateGhost();
    void placeBuilding();
    void showProgress();
    // A building's door shown at a frame: its door sound as it starts to
    // open or to shut (the door component's, 0x5d89b0 / 0x5d8a10).
    void doorSound(int unit, int frame);
    void combatStep(); // what combat did, to draw
    void drawCombat();
    bool visible(const Unit &u) const;
    void ensureBriefingSurvey();
    bool briefingSurveyed(int bx, int by) const;
    // The Tricorder's stamps for a world's objects (STNW.exe 0x5321e0): its
    // buildings and armed units that `shown` passes, and the cross.
    std::vector<TricorderStamp> tricorderStamps(const World &world, const std::function<bool(const Unit &)> &shown,
                                                float crossX, float crossY) const;
    // A building drawn from the world rather than the colony's list: the
    // other sides' (as the fog shows them), and the player's own that the
    // colony doesn't hold (R8's abandoned base, K7's escape pods).
    bool drawnFromWorld(const Unit &u) const;
    // What moves is drawn between ticks (mission_sim.h's tickShare): a
    // unit as far from where the last tick found it to where it is (its
    // place, heading and turret); a bee from where it was as the last
    // tick began (by id: x, y, heading, lift), noted as each tick begins
    // (MissionSim::advance's beforeTick).
    struct Pose {
        float x;
        float y;
        float heading;
        float turretYaw;
    };
    Pose drawnAt(const Unit &u) const;
    void noteBees();

    // --- Play's controls (mission_input.cpp) ---------------------------------
    bool playEvent(const Event &ev); // true if play used it
    bool pressButton(int x, int y, bool right = false, int clicks = 1);
    int panelAt(int x, int y) const; // the topmost panel there (its index in panels), or -1
    // The selection replaced by these units: no building picked, nothing
    // asked about one, the hub's details put away (as a click selects).
    void selectUnits(const std::vector<int> &ids);
    void selectAllOfKind(char k);
    void orderOn(int target);
    void openPlaybook(int target, float gx, float gy);
    void playbookOrder(char order);
    void rallySelected();
    void jumpTo(int slot);
    // Keeps play_.lastPushed up with the selection (see there).
    void noteSelection();
    // Battle group n selected and the camera to its first member (Shift+N,
    // a JUMP TO group slot; 0x55a190).
    void recallGroup(int n);
    void cycleCamera(bool buildings);
    void doubleClicked(int unit);
    void followInF1(int unit);
    void cameraTo(const Unit &u);

    // --- Play's panels (mission_hud.cpp) -------------------------------------
    void drawInterface();
    // The page arrows; each is a button only while there's a page that way
    // (0x5399e0, 0x539a10: else it shows idle and does nothing).
    void drawPageArrows(int panelX, int rowY, int page = 0, int pages = 1);
    // A panel's opacity button, clickable (its fading on or off).
    void addOpacityButton(const std::string &panel, int x, int y, int w, int opacityY);
    void drawPlay();
    void drawUnderHud();
    static constexpr int kBoxDrag = 5; // a drag this far (either way) is a box, not a click (0x55d7f1)
    void drawPlaybook();
    Rect playbookIcon(int i) const; // the playbook's i-th icon, in its column as last drawn
    std::string compassStrip() const;
    Rect fullTricorderRect(int &tiles) const;            // the full-screen Tricorder's map, and its zoom
    Color blipColour(const Unit &u, bool alerted) const; // a Tricorder blip's fill
    // A briefing's relief step: the full-screen Tricorder, as the game
    // shows it, round the step's target.
    void drawBriefingTricorder();
    // The ground the player's side has surveyed as its mission starts (its
    // starting objects' fog marks), for a briefing's Tricorder: by mission
    // and side, made the first time it's asked for.
    std::string _briefingSurveyOf;
    std::vector<uint8_t> _briefingSurvey; // per block, 1 surveyed
    int _briefingSurveyW = 0;
    // The Tricorder's relief a click is on: the full-screen one's, else
    // the small one's as last drawn (its w 0 if there's none); and a
    // relief at a place, its view's camera as it is now.
    Relief tricorderRelief() const;
    Relief tricorderRelief(const Rect &map, int tiles) const;
    void drawTricorderMap(const Relief &relief);
    std::string tricorderReadout(const Relief &relief) const;
    void drawSceneInset(const Rect &at);
    void drawSceneInset(const Rect &at, const std::vector<uint8_t> &scene);
    // A briefing step's scene dialog (BriefingStep::sceneSlot): the view
    // the step isn't showing, small, in its slot.
    void drawBriefingScene();
    std::vector<uint8_t> _briefingGround; // the playfield, for a relief step's scene dialog
    std::string tricorderReadoutAt(float wx, float wy,
                                   float reach) const; // the selection box, the full-screen Tricorder
    std::vector<int> allyRaces() const;
    // NEW WORLDS with one object picked: STNW.exe's pager (0x54f400). Each
    // page has its title; most have the object's header (portrait, health
    // bar, name, status, shield cover; EFFICIENCY too on a building's), then
    // sections, each an icon and a label block with its values 70 to the
    // right (0x5542e0).
    struct ObjectSection {
        std::string icon; // the theme's picture (pwricon ...), or
        int portrait = 0; // an object type's portrait
        // lines split by '\n'
        std::string labels;
        std::string values;
        int h = 39;          // its text's height (the next one max(h, 32) + 1 below)
        float bar = -1;      // a progress bar under the page's foot section (0-1), or none
        std::string action;  // a click on it (a site's cancel, an upgrade ordered)
        std::string picture; // or a portrait by name (an upgrade's building's)
        ObjectSection(std::string icon, int portrait, std::string labels, std::string values, int h = 39,
                      float bar = -1, std::string action = {})
            : icon(std::move(icon)), portrait(portrait), labels(std::move(labels)), values(std::move(values)), h(h),
              bar(bar), action(std::move(action)) {}
    };
    struct ObjectPage {
        std::string title;
        bool header = true;
        bool efficiency = false;
        std::vector<ObjectSection> sections;
    };
    std::vector<ObjectPage> objectPages(const Unit &u) const;
    // The header's name, status and shield cover.
    std::array<std::string, 3> objectHeader(const Unit &u) const;
    std::vector<std::string> staffCards() const;
    std::vector<std::string> trainingLines() const;
    const ColonyStructure *structureOf(int unit) const; // the colony's building's, or none
    std::vector<int> pendingBuilds() const;
    int menuLines(int lh) const;
    void drawMenu(int x, int ty, int w, const std::vector<const VehicleType *> &vehicles,
                  const std::vector<const BuildingType *> &buildings, size_t jobs);
    const char *buildMenuTitle() const;
    const char *pendingOrderName() const;

    // --- The briefing (mission_briefing.cpp) ---------------------------------
    // The briefing player: steps run one after another, each as long as its
    // clip (a few seconds when it has none, or its clip is missing).
    void startBriefing();
    void stopBriefing();
    void startStep(int step);
    void flyScene(int index, uint64_t nowMs);
    void drawBackdrop(BriefingView view);
    // The game's own art for the briefing's scenes, when the archives have
    // it (glblgui.cat, glblgame.cat): each side's emblem screen, and the
    // Tabula Rasa galaxy model with its textures.
    void loadBriefingArt();
    bool loadScreen(const std::string &prefix, Texture &out) const;
    bool drawEmblem(char side);
    bool drawGalaxy();
    // The briefing's light (STNW.exe: its views draw through the mission
    // planet's camera, 0x4e4ef0 -> 0x52c730, with the play's sun turning,
    // 0x52d260): the sun's direction, and a face's light per channel, its
    // normal as the model has it (pointing inward). False without a planet.
    bool briefingSun(std::array<float, 3> &sun) const;
    std::array<float, 3> briefingLit(float nx, float ny, float nz, float fallback) const;
    void loadStarSystem(); // the one the mission's table names
    bool drawStarSystem();
    // A model turning on the grid, with its textures (loaded once).
    bool drawModel(const std::string &name, char race, bool solid = false);

    // --- The run (mission_flow.cpp) ------------------------------------------
    void startFlow();
    void endFlow();
    // After the report's CONTINUE: the next mission on a win, the same one
    // again on a loss (levels.h nextLevel), else the run's end.
    void continueFlow();
    // After a win: the next level's number into game.ini (campaign.h).
    void recordWin();
    void drawFlow();
    std::string levelLabel() const;

    // --- Voices, sounds and music (mission_audio.cpp) ------------------------
    void speak(const std::string &what);
    void unitSpeaks(int unit, int group);
    void orderSpoken(bool moving);
    audio::SoundHandle playAt(const std::string &archive, const std::string &stem, float x, float y, float gain);
    void ambientTick(); // the planet's ambient sounds, as each tick begins
    void playClip(int index);
    void stopClip();
    void startMusic(); // the shown map's planet theme, looped
    void stopMusic();
    bool clipPlaying() const;
    // Reads and decodes one of the game folder's sound files.
    std::shared_ptr<const audio::Sound> loadSound(const std::string &stem);

    audio::SoundHandle _objectSoundHandle = audio::kNoSound; // the last double-clicked building's
    int _meteorsHeard = 0;        // the last meteor whose sound has played (its spark's serial)
    std::set<int> _meteorsLanded; // those whose impact has been heard (their sparks' serials)
    // The meteor's sprites (glblgame.cat): its head, its trail's puffs (4 x 8
    // frames) and its impact (4 x 8 frames); loaded the first time one shows.
    std::array<Texture, 4> _meteorSprites; // head, trail, explosion, flare_a
    std::array<Texture, 8> _lensSprites;   // the flares' ghosts (lns_*)
    bool _lensLoaded = false;
    std::map<char, Texture> _impactSprites;     // each race's impact sheet (fimpact, kimpact, ...)
    std::map<char, GeoModel> _impactCaps;       // and its cap model (geo/fed/fimpact.geo, ...)
    Texture _shockRing;                         // conc_rng.lbp: the shock ring's 4 x 4 sheet
    std::map<std::string, Texture> _fxTextures; // the weapons' beams, bolts, flares and smoke, by name
    const Texture &fxTexture(const std::string &name);
    std::map<std::string, GeoModel> _fxModels; // the muzzles' meshes, by name
    const GeoModel &fxModel(const std::string &name);
    bool _meteorSpritesLoaded = false;
    std::array<audio::SoundHandle, 4> _ambientHandles{audio::kNoSound, audio::kNoSound, audio::kNoSound,
                                                      audio::kNoSound};
    // The ambient sounds' draws: apart from rng_ (whose draws the tests
    // follow), and seeded the same at each mission's start, so a run
    // plays out alike every time.
    std::minstd_rand _ambientRng{kAmbientSeed};
    static constexpr uint32_t kAmbientSeed = 0x5eed;
    std::map<std::string, std::shared_ptr<const audio::Sound>> _archiveSounds; // decoded, by archive/stem
    std::map<int, audio::SoundHandle> _driveHandles;                           // each unit's start-up sound
    // Escape's box's buttons, as last drawn
    Rect _quitYes;
    Rect _quitNo;
    int _quitHeld = 0; // the box's button pressed and held: 1 YES, 2 NO
    bool _unfocused = false;
    bool _focusFreeze = true;
    static constexpr size_t kMultiPage = 15; // MULTISELECTION entries a page
    static constexpr int kMultiCellW = 46;
    static constexpr int kMultiCellH = 48;
    std::minstd_rand _rng{std::random_device{}()};
    std::map<std::string, uint64_t> _spokenAt;         // each clip, when it last played
    audio::SoundHandle _stingHandle = audio::kNoSound; // the colony's danger music
    struct BriefingModel {
        TexturedModel model;
        bool ok = false;
    };
    std::map<std::string, BriefingModel> _models;
    // Each race's briefing wallpaper (lbp/gui/<race>/wallpapr.lbp), by
    // side: tiled behind the model views.
    std::map<char, Texture> _wallpapers;
    const Texture &wallpaper(char side);
    std::vector<TextureFile> _textureFiles;

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<Level> _missions;
    CampaignProgress _progress; // game.ini's (campaign.h); unread without a progress file
    GameIni _progressFile;      // game.ini, kept as the game keeps it
    audio::Mixer *_mixer;
    int _musicVolume = 160; // the music's: the front end's slider (0-127) x 2
    WorldView _view;        // the play world drawn, and its cameras
    std::vector<GameFont> _fonts;
    const GameFont *_font = nullptr;
    // The game folder's loose MP3s, by upper-case stem (F1005 -> its path).
    std::map<std::string, std::filesystem::path> _mediaFiles;

    bool _shown = false; // a mission has been shown
    bool _hasMap = false;
    bool _dirty = true;
    bool _briefing = true;
    bool _wasPlaying = false;
    int _current = 0;
    int _side = 0;
    int _page = 0; // the briefing's page of text shown (a data viewer page's)
    int _clip = 0;
    std::string _mapName;
    std::string _mapNote;
    std::string _tableName;
    std::string _status;
    std::string _soundStatus;
    std::vector<Page> _pages;
    std::vector<std::string> _clips; // stems, in order
    StringTable _table;
    std::vector<BriefingStep> _script;
    std::map<char, Texture> _emblems; // 640 x 480, by side
    std::map<char, Texture> _losses;  // the mission lost screens, by side
    // A mission played through as the game runs it: a loading box, the
    // briefing, a loading box, play; once won or lost, the debriefing box,
    // then the won or lost screen with the MISSION REPORT and CONTINUE.
    enum class Flow { kNone, kLoading, kBriefing, kStarting, kPlaying, kDebriefing, kReport };
    Flow _flow = Flow::kNone;
    // The loading boxes stay only while the loading lasts, as the game's
    // do (the recordings' 3-10 s were the player's clicks): here a frame.
    static constexpr uint64_t kLoadingMs = 1;
    static constexpr uint64_t kStartingMs = 1;
    // The debriefing (STNW.exe's default, which every mission uses): the
    // race's emblem for 5 script seconds, then the background and the
    // mission report until CONTINUE.
    static constexpr uint64_t kDebriefLogoMs = 4000;
    static constexpr uint64_t kFlowUnstarted = ~uint64_t(0);
    uint64_t _flowStartMs = 0;
    bool _flowWon = false;
    Rect _continue; // the CONTINUE button
    // The briefing's buttons in a mission's run: MISSION starts play, NEXT
    // skips to the next scene (none on the last, which stays up).
    Rect _missionButton;
    Rect _nextButton;
    Rect drawButton(const std::string &label, int right, int top);
    void drawBriefingButtons();
    void drawBriefingPage();
    bool onLastStep() const { return _step + 1 >= int(_script.size()); }
    bool flowScreen() const {
        return _flow == Flow::kLoading || _flow == Flow::kStarting || _flow == Flow::kDebriefing ||
               _flow == Flow::kReport;
    }
    GeoModel _galaxy;
    std::vector<Texture> _galaxyTextures;  // in the order its faces number them
    std::vector<std::string> _systemNames; // geo/solsys/'s systems
    std::string _systemName;
    GeoModel _system;
    StarSystemLayout _systemLayout;
    std::vector<Texture> _systemTextures; // per texture number
    Rasterizer _raster;
    bool _running = false;
    bool _stepOnMap = false;
    uint64_t _stepStartMs = 0; // when the briefing's step began
    // A ground step's camera (STNW.exe's orbit camera, mode 1): circling the
    // object at its site, of radius orbitR_, from when the step began.
    bool _orbiting = false;
    bool _circling = false; // its camera in mode 8, 11 or 12 (circlingEye), not the orbit
    float _orbitX = 0;
    float _orbitY = 0;
    float _orbitZ = 0;
    float _orbitR = 0;
    float _orbitDirX = 1;
    float _orbitDirY = 0;
    float _orbitK = 2.5f; // the orbit's distance factor, d x 0.00125 (2000: 2.5, a ground view's)
    // Each briefing camera, kept the whole briefing by its object (0x5d01e0
    // takes up a camera already on the step's object, overwriting only its
    // mode and second object), ticked every world tick on screen or not
    // (0x5cfed0), as of when it was last set: its d, its mode 1 orbit's
    // angle (+0x164, 256 a tick in mode 1, 0x5d293e), and the circling
    // modes' (8, 11, 12) own u16 angle (+0x17c, 0x100 a tick, 0x5d4b89),
    // both from 0 when it's made (0x5d1e50, 0x5d1e68) and never reset; and
    // what only its constructor sets by the mode it's made in (0x5d1f06):
    // its across and up factors (+0x130, +0x138: 1.6 and 0.4, a mode 11's
    // 0.6), height (+0x15c: 0, mode 11's 500, mode 12's 4000) and mode
    // 11's countdown (+0x180: 50, else 0), which, counted down in mode 11
    // only (0x5d4b30), takes 0.0125 off each factor above 0.1 the tick it
    // reaches 0.
    struct BriefingCamera {
        float d = 1000;
        int mode = 3;        // the mode it's ticked in (a hub's load-time camera's 3)
        float turns = 0;     // +0x164 at setMs, in turns
        float spin = 0;      // +0x17c at setMs, in turns
        float countdown = 0; // +0x180 at setMs, in ticks
        float across = 1.6f;
        float up = 0.4f;
        float height = 0;
        uint64_t setMs = 0;
        // Made by a step in this mode (0x5d1f06).
        void made(int m);
        // Its ticks (fractions too) run as the camera manager runs them.
        void run(float ticks);
        // Its ticks since setMs run, to nowMs.
        void advance(uint64_t nowMs);
        // As of nowMs, unchanged.
        BriefingCamera at(uint64_t nowMs) const {
            BriefingCamera c = *this;
            c.advance(nowMs);
            return c;
        }
    };
    std::map<std::string, BriefingCamera> _cameraDistances; // by its object (id), else its name or place
    std::string _stepCamera;                                // the step's camera's key ("" none)
    // A step's camera taken up (made if new), its mode and distance code
    // set and ticked once at once (0x4d7fb2-0x4d80bd).
    BriefingCamera &takeCamera(const std::string &key, bool loadTime, const BriefingStep &s);
    bool hasLoadCamera(const Unit &u) const; // (a hub's, made as the world loads)
    // The step's camera, as last set (nullptr if none).
    const BriefingCamera *stepCamera() const;
    // The circling modes' eye about the object, in world axes (0x5d4b89):
    // k (across R cos t, across R sin t, (up R + height)(cos t + 3) / 4),
    // k = d x 0.00125, t its +0x17c.
    static void circlingEye(const BriefingCamera &cam, float r, float &x, float &y, float &z);
    uint64_t _orbitStartMs = 0;
    float _orbitPhase = 0; // the orbit's angle at orbitStartMs_, in turns
    // The step's camera eased (BriefingStep::lag 1): its eye where it is,
    // its speed, the last tick stepped; and mode 13's look-at point.
    bool _lagged = false;
    bool _shoulder = false;
    float _lagX = 0;
    float _lagY = 0;
    float _lagZ = 0;
    float _lagV = 0;
    uint64_t _lagMs = 0;
    float _lookX = 0;
    float _lookY = 0;
    float _lookZ = 0;
    float _wantX = 0;
    float _wantY = 0;
    float _wantZ = 0;
    void placeEye(float tx, float ty, float tz, float ex, float ey, float ez, uint64_t nowMs);
    void liftEye(float ax, float ay, float az, float &ex, float &ey, float &ez, float &vx, float &vy, float &vz);
    void turnView(float tx, float ty, float tz);
    float lagRoll() const;
    std::map<int, std::pair<int, int>>
        _sceneUnits;             // a followed ground scene's unit in the briefing world: its id, its next waypoint
    int _cameraUnit = 0;         // the briefing camera's object in the briefing's world (0 none)
    uint64_t _briefingSimMs = 0; // when the briefing's world last ran
    // camera mode 2's fixed eye (orbitCamera)
    bool _mode2 = false;
    bool _mode2Fresh = false;
    float _m2X = 0;
    float _m2Y = 0;
    float _m2Z = 0;
    // a lagged camera's view, eased (turnView)
    float _lagDirX = 0;
    float _lagDirY = 0;
    float _lagDirZ = 0;
    float _spinX = 0;
    float _spinY = 0;
    float _spinZ = 0;
    // and its up, eased (turnView)
    float _lagUpX = 0;
    float _lagUpY = 0;
    float _lagUpZ = 1;
    // (the up's spin, +0xdc)
    float _upSpinX = 0;
    float _upSpinY = 0;
    float _upSpinZ = 0;
    // its object where it was when the eye last moved
    float _lagObjX = 0;
    float _lagObjY = 0;
    float _lagObjZ = 0;
    bool _lagObjSet = false; // and its spin (0x514eb0's, 65536ths of a turn a tick)
    void orbitCamera(uint64_t nowMs);
    // The mission's script, being walked through: in play the
    // simulation's, else its own (stepScript's).
    MissionRun *_run = nullptr;
    std::unique_ptr<MissionRun> _pageRun;
    std::vector<ScriptEvent> _walk;
    size_t _walkPos = 0;
    std::vector<std::pair<std::string, std::string>> _log; // sender, text
    std::vector<int> _logFaces;                            // each message's face number (0: its section's)
    std::string _walkNote;
    GameUi _ui;
    char _uiSide = 0;
    std::unique_ptr<ColonyLayout> _colony;
    // In play: the mission being played (mission_sim.h), and its parts.
    std::unique_ptr<MissionSim> _sim;
    // The mission's world as it starts, never run: what a briefing's map
    // views show of the sides' buildings and vehicles (the game briefs
    // over the level's world as it's made). Made as a briefing starts.
    std::unique_ptr<MissionSim> _briefingWorld;
    std::vector<UnitDraw> briefingVehicles() const;
    // The colony's capacity carried from mission to mission in this
    // session, as the game's (docs/engines/newworlds/systems/economy.md#the-economy): the next mission played
    // starts from it (U, between missions, puts it back to 50); and the
    // one the mission being played started from (saved with it).
    CarriedCapacity _carried;
    CarriedCapacity _carryIn;
    World *_world = nullptr;
    // The sun's clock this run (sunTick).
    int sunTick(const World *world, int tick);
    static constexpr float kSunAtZero = -1.5707963f; // (due south at the clock's 0)
    uint32_t _sunTicks = 0;
    int _sunLastTick = 0;
    const World *_sunWorld = nullptr;
    Economy *_economy = nullptr;
    // The colony's buildings' world objects (-1 once destroyed) and
    // economy structures, the bees in the hub (by kind) and all of them.
    const std::vector<int> &colonyObjects() const;
    const std::vector<int> &structureIds() const;
    const std::map<std::string, int> &beesHoused() const;
    int housed() const { return _sim ? _sim->housed() : 0; }
    // The playbook (docs/engines/newworlds/systems/interface.md#orders): the orders a double click offers for
    // the selection and what was clicked, as a column of icons beside the
    // Tricorder. Each entry: its icon, its name, and the order (f follow
    // and attack, b assault, c capture, s/m/e scans, r attack en route,
    // l protect from location, v move without attacking, y back to the
    // rally point, a protect area).
    struct PlaybookEntry {
        const char *icon;
        const char *name;
        char order;
    };
    // Buttons drawn on the panels this frame: where, and what they do.
    struct PanelButton {
        Rect at;
        std::string action;
    };
    // The panels drawn this frame, in order (each over those before): where,
    // and its first button in buttons (those after it, up to the next
    // panel's, are its own). A click inside one is the interface's.
    struct PanelArea {
        Rect at;
        size_t firstButton;
    };
    // A shot's strike: on a unit (target), its race's impact dish, facing
    // back up the shot's way from (x0, y0); on the ground, a flash.
    struct Flash {
        float x0;
        float y0;
        float x1;
        float y1;
        WeaponKind weapon;
        uint64_t until;
        int target = 0;
        uint64_t start = 0;
    };
    // A gun firing: its race's muzzle flare at its muzzle over 16 ticks.
    struct MuzzleFlash {
        int unit;
        char side;
        uint64_t start;
    };
    // A puff of a shell's smoke trail.
    struct Puff {
        float x;
        float y;
        float z;
        uint64_t start;
    };
    // Something destroyed: its flash, the shock ring and the fireballs,
    // by its radius r, from its middle z.
    struct Blast {
        float x;
        float y;
        float size;
        uint64_t start;
        float z = 0;
        float r = 500;
        bool building = false;
        uint32_t seed = 1;
    };
    // What play's panels show and wait on, and what it draws between
    // ticks: nothing open, picked or asked as a mission starts (and once
    // it stops), so none of it outlives its play (resetPlayUi()).
    struct PlayUi {
        bool quitAsked = false; // Escape's box up
        bool paused = false;
        bool boxing = false;        // a left drag's box being drawn
        bool tricorderFull = false; // the full-screen Tricorder (Tab)
        std::vector<Flash> flashes;
        std::vector<MuzzleFlash> muzzles;
        std::vector<Puff> puffs;
        uint64_t lastPuffMs = 0;
        std::vector<Blast> blasts;
        char pendingOrder = 0;
        bool researchMenu = false;
        bool vehicleMenu = false; // the vehicle yards' list shown (V)
        bool buildMenu = false;
        bool ghostOk = false;
        std::string placing; // the type being placed, or empty
        // where its hologram stands
        int ghostA = -1;
        int ghostB = -1;
        int selectedBuilding = 0;    // a building selected (its unit id), its details in NEW WORLDS
        int razeAsked = 0;           // DEMOLISH pressed: the building asked about (yes / no)
        int cancelAsked = 0;         // a site or upgrade picked on the colony's details (yes / no)
        int orderAsked = 0;          // a vehicle order picked on the yards' list (a second click cancels it)
        int cancelFrom = 0;          // the building whose details it was picked on (the hub)
        bool colonyDetails = false;  // the hub's INFO: the colony's details instead of the hub's
        bool staffView = false;      // the STAFF panel: the officers' cards
        bool trainingView = false;   // its TRAINING list: the officers' courses
        int pickedOfficer = -1;      // a card picked: the next building or vehicle clicked takes them
        uint64_t officerClickMs = 0; // when a card was last clicked (a double click: the camera to them)
        std::vector<PlaybookEntry> playbook;
        int playbookTarget = 0; // what it was opened on (0: the ground)
        float playbookX = 0;
        float playbookY = 0;
        std::array<int, 2> playbookAt{}; // its column's top-left
        int multiPage = 0;
        // The one object's pages (and the hub's INFO pages, kept apart, as
        // the game's two pagers): the page shown; back to the first when
        // another object is picked.
        int objectPage = 0;
        int detailsPage = 0;
        int pagedObject = 0;
        bool pagingDetails = false;
        std::set<int> multiTicked;
        // What NEW WORLDS shows as the mission starts, until the player
        // picks something: the level's last selection set with a member
        // (selection_sets.h; nothing is selected in the world).
        std::vector<int> startSet;
        int commandPage = 0; // the COMMAND panel's page of objectives
        std::map<int, std::array<float, 5>> beesBefore;
        // The selection last pushed into the groups' history (0x559f70: every
        // selection of objects, not a deselection; as the play starts, the
        // level's starting set). Ctrl+N stores it as battle group N
        // (0x55a160), and JUMP TO's slot takes its first member's
        // portrait then, unchanged after (0 until the first store).
        std::vector<int> lastPushed;
        std::array<int, 5> groupPicture{};
        std::array<int, 5> jumpedTo{}; // JUMP TO: each class's object the camera went to last
        // Shift+B / Shift+V: where the camera went last
        int cycledBuilding = 0;
        int cycledVehicle = 0;
        int followed = 0;                          // the object F1's camera follows
        int alertedLast = 0;                       // Space: the alerted object the camera went to last
        int menuPage = 0;                          // the build or vehicle menu's page
        std::pair<int, uint64_t> menuFlash{-1, 0}; // the menu item last clicked, and when
        int commsShown = -1;                       // the message COMMUNICATIONS shows (-1: the latest)
        bool commsClosed = true;                   // put away (as it starts, and with X) until a message or COMMS
        // The panels' slides (STNW.exe moves a panel from its shut place to
        // its open one at 0.4 pixels a millisecond, 0x549170): NEW WORLDS
        // and the TRICORDER from the play's start, COMMUNICATIONS the first
        // time it shows (later it just appears, 0x529a10).
        uint64_t slideStartMs = 0;
        uint64_t commsSlideMs = 0;
        bool commsSlid = false;
        // The opacity buttons (0x548bf0, 0x534400): each panel's fading,
        // off as the play starts; on, the panel fades to alpha 64 while the
        // pointer is away from it (0.764 a millisecond) and back to 255
        // when it comes over it (1.91 a millisecond). By the panel's title.
        struct Fade {
            bool on = false;
            float alpha = 255;
            uint64_t lastMs = 0;
        };
        std::map<std::string, Fade> fades;
        bool commandShown = false; // the objectives panel (MISSION shows or hides it; the game shows none at the start)
        bool allyOpen = false;     // the ALLY page
        int allyPick = -1;         // its race clicked (a slot): the postures offered
        std::set<int> shownOthers; // the other sides' buildings in sight
        std::vector<std::pair<int, float>> otherBuildings; // the other sides' shown: unit id, progress shown
        // Each building's door as last shown (frame 0-7), whether its
        // opening sound has played since it was last shut, and whether its
        // last step shut it (doorSound).
        struct DoorShown {
            int frame = 0;
            bool opened = false;
            bool shutting = false;
            bool placed = false; // its emitter's place, where it was first seen
            float x = 0;
            float y = 0;
        };
        std::map<int, DoorShown> doors;
        std::map<int, int> unitVoices;    // each vehicle's voice, once it's spoken
        std::vector<int> spokenSelection; // the selection its first vehicle last answered
        std::vector<PanelButton> buttons;
        std::vector<PanelArea> panels;
    };
    PlayUi _play;
    uint64_t _blinkPhase = 0; // the Tricorder's blink, as last drawn (nowMs / 500)
    double _edgeClock = 0;
    float _edgeSpeed = 0;    // edge scrolling's speed, units a tick
    int _edgeTicks = 0;      // F1's edges raise and lower the camera every fourth tick
    bool _mouseSeen = false; // the pointer has moved (it starts at 0, 0)
    int _tricorderZoom = 1;  // 0 X4 (16 tiles across), 1 X2 (the start), 2 X1
    // The Tricorder's view: 0 Starship, 1 Relief (play's), 2 Relief orbit,
    // 3 Relief fixed (docs/engines/newworlds/systems/tricorder.md#the-tricorder). Only a briefing step sets
    // another in the game (with the zoom and scheme); play starts afresh in
    // Relief.
    int _tricorderView = 1;
    int _sideW = 120; // the right-hand panels' width, as last drawn
    // The other sides, and combat: each colony building's object in the
    // world (0 once destroyed), shots and blasts being drawn, and the
    // sites the scripts have heard seen or approached.
    AiSides *_ai = nullptr;
    // Scans, captures and officers; a field order waiting for its target
    // (s, m, e: a scan; c: a capture; 0 none).
    FieldWork *_fieldWork = nullptr;
    Research *_research = nullptr;     // the side's research, and its list shown (R)
    ScriptEffects *_effects = nullptr; // the script's effects in play
    Fog *_fog = nullptr;               // the fog of war
    int _playerSlot = 0;
    size_t _shownBuildings = 0;
    size_t _buildingsShown = 0; // all the map's, the colony's first
    Rect _tricorder;            // the TRICORDER panel's map, as last drawn
    bool _playing = false;
    int _mouseX = 0;
    int _mouseY = 0;
    int _boxX = 0;
    int _boxY = 0;
    uint64_t _lastTickMs = 0;
    ColonySite _colonySite;
    bool _colonyShown = true;
    bool _interface = false;
    int _step = 0;
    int _savedColouring = 0;
    // stepEndMs_: when a step without a playing clip ends
    uint64_t _nowMs = 0;
    uint64_t _stepEndMs = 0;
    uint64_t _lastTurnMs = 0;
    uint64_t _stepMinimumMs = 0; // a step with a clip lasts at least until then
    uint64_t _stepDoneMs = 0;
    float briefingBoxAlpha() const; // when the step's clip and time ran out (0 not yet): the next a second on
    // The briefing scene playing (-1 none): its unit's place, heading, next
    // waypoint, and when it last moved.
    int _scene = -1;
    int _sceneLeg = 0;
    float _sceneX = 0;
    float _sceneY = 0;
    float _sceneZ = 0;
    float _sceneHeading = 0;
    uint64_t _sceneMs = 0;
    uint64_t _sceneStartMs = 0;
    // The speech channels (docs/engines/newworlds/systems/sound.md#sounds): clipHandle_ the officers' (1),
    // which the briefings, the script's messages and announcements and the
    // vehicles' voices use too; buildingClipHandle_ the finished
    // buildings' (0).
    audio::SoundHandle _clipHandle = audio::kNoSound;
    audio::SoundHandle _buildingClipHandle = audio::kNoSound;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _musicName;
};

} // namespace reluva::newworlds
